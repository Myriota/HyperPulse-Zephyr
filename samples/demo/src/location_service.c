/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  location_service.c
 * @brief Location fixes from the HyperPulse library.
 *
 * SPDX-License-Identifier: BSD-3-Clause-Attribution
 *
 * This file is licensed under the BSD with attribution  (the "License"); you
 * may not use these files except in compliance with the License.
 *
 * You may obtain a copy of the License here:
 * LICENSE-BSD-3-Clause-Attribution.txt and at
 * https://spdx.org/licenses/BSD-3-Clause-Attribution.html
 *
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *****************************************************************/
#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "hyperpulse_lib.h"
#include "location_service.h"

LOG_MODULE_REGISTER(location_service, LOG_LEVEL_INF);

// Time allowed on top of the fix timeout for the answer to arrive.
#define ANSWER_MARGIN_S 120

// How often to call the wait callback while waiting for an answer.
#define WAIT_POLL_MS 100

#define AT_CMD_BUF_SIZE      64
#define AT_RESPONSE_BUF_SIZE 64

// Queue size 1: keep only the latest answer.
K_MSGQ_DEFINE(answer_queue, sizeof(location_info_t), 1, 4);

static int send_at_command_check_ok(const char *const cmd)
{
	char response[AT_RESPONSE_BUF_SIZE] = {0};

	if (hyperpulse_lib_send_at_command(cmd, response, sizeof(response)) != 0 ||
	    strstr(response, "OK") == NULL) {
		LOG_ERR("AT command failed: %s", cmd);
		return -EIO;
	}

	return 0;
}

int location_service_set_source(const location_source_t source)
{
	char command[AT_CMD_BUF_SIZE];

	snprintf(command, sizeof(command), "AT#MLOCSRC=%d", source);

	return send_at_command_check_ok(command);
}

int location_service_parse_notification(const char *const response, location_info_t *const location)
{
	// Expecting: #MLOCATION: <accuracy>,<lat>,<lon>,<elev>,<timestamp_s>,
	// or, if the fix timed out: #MLOCATION: -1,,,,,<next_fix_s>

	if (!response || !location || strncmp(response, "#MLOCATION:", 11) != 0) {
		return -EINVAL;
	}

	int32_t acc, lat, lon, elev;
	time_t timestamp;

	int32_t next_fix_s = 0;
	if (sscanf(response, "#MLOCATION: %d,,,,,%d", &acc, &next_fix_s) == 2 &&
	    acc == LOCATION_ACCURACY_TIMEOUT) {
		LOG_DBG("#MLOCATION: fix timed out, next_fix_s=%d", next_fix_s);
		*location = (location_info_t){.accuracy = LOCATION_ACCURACY_TIMEOUT,
					      .next_fix_s = next_fix_s};
		return 0;
	}

	int parsed = sscanf(response, "#MLOCATION: %d,%d,%d,%d,%jd,", &acc, &lat, &lon, &elev,
			    &timestamp);
	if (parsed != 5) {
		return -EINVAL;
	}

	LOG_INF("#MLOCATION: acc=%d lat=%d, lon=%d, elev=%d, timestamp=%jd", acc, lat, lon, elev,
		timestamp);

	*location = (location_info_t){
		.accuracy = acc,
		.position = {.latitude = lat, .longitude = lon, .elevation_mm = elev},
		.timestamp_s = timestamp,
	};

	return 0;
}

void location_service_handle_notification(const char *const response)
{
	location_info_t location;

	if (location_service_parse_notification(response, &location) != 0) {
		LOG_ERR("Failed to parse location notification: %s", response);
		return;
	}

	// A timeout with a retry time is from one of the library's own fixes, not an answer.
	if (location.accuracy == LOCATION_ACCURACY_TIMEOUT && location.next_fix_s != 0) {
		LOG_DBG("Ignoring the timeout of a library fix, retry in %d s",
			location.next_fix_s);
		return;
	}

	// Keep only the latest answer. This is the only producer, so the put after the purge
	// cannot fail.
	k_msgq_purge(&answer_queue);
	(void)k_msgq_put(&answer_queue, &location, K_NO_WAIT);
}

int location_service_get_fix(const location_request_t *const request,
			     location_info_t *const location, location_service_wait_cb_t on_wait)
{
	if (!request || !location) {
		return -EINVAL;
	}

	// Drop an answer to an earlier request, or a fix the library ran for its own use.
	k_msgq_purge(&answer_queue);

	char command[AT_CMD_BUF_SIZE];
	snprintf(command, sizeof(command), "AT#MLOCATION?%u,%u,%u,%u", request->method,
		 request->accuracy, request->max_age_last_update_s, request->timeout_s);
	if (send_at_command_check_ok(command) != 0) {
		return -EIO;
	}

	const uint32_t wait_s = request->timeout_s + ANSWER_MARGIN_S;
	const int64_t deadline_ms = k_uptime_get() + (int64_t)wait_s * MSEC_PER_SEC;

	while (true) {
		const int64_t remaining_ms = deadline_ms - k_uptime_get();
		if (remaining_ms <= 0) {
			LOG_ERR("No GNSS fix response in %u s", wait_s);
			return -EAGAIN;
		}

		if (k_msgq_get(&answer_queue, location,
			       on_wait ? K_MSEC(WAIT_POLL_MS) : K_MSEC(remaining_ms)) == 0) {
			break;
		}

		if (on_wait) {
			on_wait();
		}
	}

	if (location->accuracy == LOCATION_ACCURACY_TIMEOUT) {
		LOG_WRN("GNSS fix timed out");
		return -ETIMEDOUT;
	}

	if (location->accuracy < request->accuracy) {
		LOG_INF("GNSS fix accuracy %d is lower than requested %d", location->accuracy,
			request->accuracy);
	}

	return 0;
}
