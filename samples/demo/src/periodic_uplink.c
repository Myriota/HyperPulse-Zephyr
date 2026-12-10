/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  periodic_uplink.c
 * @brief Manage periodic uplink message scheduling work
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

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "configuration.h"
#include "hardware_controls.h"
#include "location_service.h"
#include "modem.h"
#include "periodic_uplink.h"

LOG_MODULE_REGISTER(periodic_uplink, LOG_LEVEL_INF);

#define INVALID_LATITUDE  -900000000
#define INVALID_LONGITUDE 1800000000
#define INVALID_ELEVATION INT16_MIN

// The HyperPulse library runs its AT#M command handlers on the calling thread, so this stack
// must also hold the library's AT#MSEND handler. Its usage depends on the library version and
// configuration.
#define UPLINK_WORK_STACK_SIZE 6144
#define UPLINK_WORK_PRIORITY   5
K_THREAD_STACK_DEFINE(uplink_work_stack, UPLINK_WORK_STACK_SIZE);

static struct k_work_q uplink_work_q;
static struct k_work_delayable periodic_uplink_work;
static bool uplink_work_initialised = false;

// Uplink message structure.
struct uplink_message_t {
	uint32_t sequence_number;    // Message count
	uint32_t time;               // Message creation time in epoch seconds
	int32_t latitude;            // Latitude scaled by 1e7
	int32_t longitude;           // Longitude scaled by 1e7
	int16_t elevation_m;         // Elevation in meters
	int8_t temperature_celsius;  // Internal temperature reading in degrees celsius
	uint16_t battery_voltage_mv; // Battery voltage in milli-volt
} __attribute__((packed));

// Bytes printed per printk() call. With deferred logging, each call is a separate log message,
// so printing one byte per call floods the log buffer and drops messages.
#define HEX_PRINT_CHUNK_SIZE 32

static void printk_buffer_hex(const uint8_t *buf, size_t len)
{
	char hex[(2 * HEX_PRINT_CHUNK_SIZE) + 1];

	for (size_t i = 0; i < len; i += HEX_PRINT_CHUNK_SIZE) {
		const size_t chunk_len = MIN(HEX_PRINT_CHUNK_SIZE, len - i);

		for (size_t j = 0; j < chunk_len; ++j) {
			snprintf(&hex[2 * j], 3, "%02X", buf[i + j]);
		}
		printk("%s", hex);
	}
	printk("\n");
}

static uint32_t next_sequence_number(void)
{
	static uint32_t sequence_number = 0;
	return sequence_number++;
}

// Get the location for a message, as set with cfg gnss_fix.
static int get_message_fix(location_info_t *const location)
{
	location_request_t request = {.method = LOCATION_METHOD_GNSS,
				      .timeout_s = LOCATION_SERVICE_FIX_TIMEOUT_S};

	if (config_get_enable_gnss_state()) {
		// Request a new valid GNSS fix.
		request.accuracy = LOCATION_ACCURACY_HIGH;
		request.max_age_last_update_s = 0;
	} else {
		// Allow reuse of the last valid GNSS fix by setting a large max age value.
		// This minimizes power consumption by avoiding a new GNSS acquisition.
		request.accuracy = LOCATION_ACCURACY_LOW;
		request.max_age_last_update_s = UINT32_MAX;
	}

	return location_service_get_fix(&request, location, NULL);
}

// Returns 0 if the message is ready to send, negative if there is no valid system time.
static int populate_uplink_message(struct uplink_message_t *msg)
{
	// Update location
	location_info_t location = {0};
	if (get_message_fix(&location) == 0) {
		msg->latitude = location.position.latitude;
		msg->longitude = location.position.longitude;
		msg->elevation_m = location.position.elevation_mm / 1000; // mm -> m
	} else {
		LOG_ERR("Failed to get location");
		msg->latitude = INVALID_LATITUDE;
		msg->longitude = INVALID_LONGITUDE;
		msg->elevation_m = INVALID_ELEVATION;
	}

	// The message time is the time the message is created. The system time is valid once the
	// library has a GNSS fix or TN network time, so read it after the fix. Without a valid
	// time the message cannot be placed in time, so do not send it.
	time_t system_time = 0;
	if (modem_get_system_time_s(&system_time) != 0) {
		LOG_ERR("Failed to get a valid system time, not sending a message");
		return -ENODATA;
	}
	msg->time = system_time;

	// Set sequence number
	msg->sequence_number = next_sequence_number();

	// Update temperature
	int8_t temperature = 0;
	if (modem_get_temperature_celsius(&temperature) == 0) {
		msg->temperature_celsius = temperature;
	} else {
		LOG_ERR("Failed to get temperature");
		msg->temperature_celsius = INT8_MIN;
	}

	// Update battery voltage
	uint16_t voltage = 0;
	if (modem_get_battery_voltage_mv(&voltage) == 0) {
		msg->battery_voltage_mv = voltage;
	} else {
		LOG_ERR("Failed to get battery voltage");
		msg->battery_voltage_mv = 0;
	}

	return 0;
}

// Periodic Uplink Message Handler to schedule messages for the network.
static void periodic_uplink_work_handler(struct k_work *work)
{
	int32_t start_time_s = k_uptime_seconds();

	// Signal activity
	hardware_control_flash_led(LED_1, 1);

	// Populate uplink message, and send it only if it has a valid time
	struct uplink_message_t msg = {0};
	if (populate_uplink_message(&msg) == 0) {
		LOG_INF("Scheduled uplink message: %u %u %d %d %d %hhd %u", msg.sequence_number,
			msg.time, msg.latitude, msg.longitude, msg.elevation_m,
			msg.temperature_celsius, msg.battery_voltage_mv);

		printk("Scheduled uplink message (hex): 0x");
		printk_buffer_hex((const uint8_t *)&msg, sizeof(msg));

		// Schedule uplink message. Its outcome is reported against msg_id in #MSENT.
		uint32_t msg_id = 0;
		int err = modem_schedule_uplink_message((const char *)&msg, sizeof(msg), &msg_id);
		if (err == -EBADMSG) {
			LOG_WRN("Queued uplink message (sequence_number: %u) without a msg_id",
				msg.sequence_number);
		} else if (err != 0) {
			LOG_ERR("Failed to schedule uplink message (sequence_number: %u) (err: %d)",
				msg.sequence_number, err);
		} else {
			LOG_INF("Queued uplink message (sequence_number: %u) as msg_id %u",
				msg.sequence_number, msg_id);
		}
	}

	// Schedule next uplink message work
	uint32_t period = config_get_uplink_message_period();
	if (period > 0) {
		const uint32_t elapsed_time_s = k_uptime_seconds() - start_time_s;
		const uint32_t delay_s = (elapsed_time_s < period) ? (period - elapsed_time_s) : 0;
		k_work_reschedule_for_queue(&uplink_work_q, &periodic_uplink_work,
					    K_SECONDS(delay_s));
	}

	return;
}

int periodic_uplink_update_period(const uint32_t new_period)
{
	if (!uplink_work_initialised) {
		// The new period will be applied when the uplink work is run.
		return 0;
	}

	return k_work_reschedule_for_queue(&uplink_work_q, &periodic_uplink_work,
					   K_SECONDS(new_period));
}

int periodic_uplink_stop(void)
{
	return k_work_cancel_delayable(&periodic_uplink_work);
}

void periodic_uplink_init_and_start(void)
{
	k_work_queue_start(&uplink_work_q, uplink_work_stack,
			   K_THREAD_STACK_SIZEOF(uplink_work_stack), UPLINK_WORK_PRIORITY, NULL);

	k_work_init_delayable(&periodic_uplink_work, periodic_uplink_work_handler);

	k_work_reschedule_for_queue(&uplink_work_q, &periodic_uplink_work, K_SECONDS(0));

	uplink_work_initialised = true;
}
