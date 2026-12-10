/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  modem.c
 * @brief Helper functions for interacting with the HyperPulse library.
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
#include <inttypes.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "modem.h"
#include "hyperpulse_lib.h"

#define STR_HELPER(x) #x
#define STR(x)        STR_HELPER(x)

#define ICCID_LEN 20

LOG_MODULE_REGISTER(modem, LOG_LEVEL_INF);

// Response buffer size for the uplink queue commands, e.g. "#MSEND: 4294967295\r\nOK\r\n".
// Kept small because AT#MSEND also holds a full uplink message in its command buffer.
#define QUEUE_AT_CMD_RESPONSE_BUF_SIZE 64

static int send_at_command_get_response(const char *cmd, char *response, size_t response_size)
{
	if (hyperpulse_lib_send_at_command(cmd, response, response_size) != 0 ||
	    strstr(response, "OK") == NULL) {
		LOG_ERR("AT command failed: %s", cmd);
		return -EIO;
	}

	return 0;
}

static int send_at_command_check_ok(const char *cmd)
{
	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	return send_at_command_get_response(cmd, response, sizeof(response));
}

// Parse an unsigned decimal: no sign, no leading space, no overflow
static int parse_u32(const char *str, const char **end, uint32_t *value)
{
	if (!isdigit((unsigned char)*str)) {
		return -EINVAL;
	}

	char *e = NULL;
	errno = 0;
	const unsigned long long v = strtoull(str, &e, 10);
	if (errno != 0 || v > UINT32_MAX) {
		return -EINVAL;
	}

	*end = e;
	*value = (uint32_t)v;
	return 0;
}

// Parse "#MSEND: <value>" at the start of a response; only the line ending may follow
static int parse_msend_value(const char *response, uint32_t *value)
{
	static const char prefix[] = "#MSEND:";
	if (strncmp(response, prefix, sizeof(prefix) - 1) != 0) {
		return -EINVAL;
	}

	const char *p = response + sizeof(prefix) - 1;
	while (*p == ' ') {
		p++;
	}

	uint32_t v = 0;
	if (parse_u32(p, &p, &v) != 0 || (*p != '\r' && *p != '\n' && *p != '\0')) {
		return -EINVAL;
	}

	*value = v;
	return 0;
}

int32_t modem_get_system_time_s(time_t *const time_s)
{
	if (!time_s) {
		return -EINVAL;
	}

	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	if (hyperpulse_lib_send_at_command("AT#MTIME?", response, sizeof(response)) != 0) {
		return -EIO;
	}

	// The library replies ERROR until it has a valid time from a GNSS fix or the TN network.
	if (strstr(response, "OK") == NULL) {
		LOG_DBG("No valid system time yet");
		return -ENODATA;
	}

	// Expecting: #MTIME: <current_time_ms>
	int64_t time_ms = 0;
	int parsed = sscanf(response, "#MTIME: %" SCNd64, &time_ms);
	if (parsed != 1) {
		LOG_ERR("Failed to parse system time from response: %s", response);
		return -EINVAL;
	}

	*time_s = (time_t)(time_ms / 1000);
	LOG_DBG("System time = %lld s", (long long)*time_s);

	return 0;
}

int32_t modem_enable_downlink_message_notification(void)
{
	// Enable downlink message notification unsolicited result code (URC).
	return send_at_command_check_ok("AT#MRECV=1");
}

int modem_get_downlink_message(const char *const response, char *message_hex,
			       uint32_t *message_length)
{
	// Expecting #MRECV: <length>,"<downlink_message>"\r

	if (!response || !message_hex || strncmp(response, "#MRECV:", 7) != 0) {
		return -EINVAL;
	}

	uint32_t length = 0;
	char fmt[32] = {0};
	snprintf(fmt, sizeof(fmt), "#MRECV: %%u,\"%%%d[^\"]", MODEM_DOWNLINK_MSG_HEX_SIZE);

	int parsed = sscanf(response, fmt, &length, message_hex);
	if (parsed != 2) {
		return -EINVAL;
	}

	if (length > MODEM_DOWNLINK_MSG_SIZE) {
		LOG_ERR("Downlink message length (%u) > buffer size (%d)", length,
			MODEM_DOWNLINK_MSG_SIZE);
		// the truncated downlink message is in message_hex.
		return -ENOBUFS;
	}

	*message_length = length;

	return 0;
}

int32_t modem_get_temperature_celsius(int8_t *const temperature_celsius)
{
	if (!temperature_celsius) {
		return -EINVAL;
	}

	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	if (hyperpulse_lib_send_at_command("AT%XTEMP?", response, sizeof(response)) != 0) {
		LOG_ERR("Failed to send temperature AT command");
		return -EIO;
	}

	if (strstr(response, "OK") == NULL) {
		LOG_ERR("Unexpected response: %s", response);
		return -EIO;
	}

	if (sscanf(response, "%%XTEMP: %hhd", temperature_celsius) != 1) {
		return -EINVAL;
	}

	LOG_DBG("Temperature = %d°C", *temperature_celsius);
	return 0;
}

int32_t modem_get_battery_voltage_mv(uint16_t *const voltage_mv)
{
	if (!voltage_mv) {
		return -EINVAL;
	}

	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	if (hyperpulse_lib_send_at_command("AT%XVBAT", response, sizeof(response)) != 0) {
		LOG_ERR("Failed to send voltage AT command");
		return -EIO;
	}

	if (strstr(response, "OK") == NULL) {
		LOG_ERR("Unexpected response: %s", response);
		return -EIO;
	}

	if (sscanf(response, "%%XVBAT: %hu", voltage_mv) != 1) {
		return -EINVAL;
	}

	LOG_DBG("Battery voltage = %u mV", *voltage_mv);
	return 0;
}

int32_t modem_schedule_uplink_message(const char *const uplink_msg, const size_t msg_len,
				      uint32_t *const msg_id)
{
	if (!uplink_msg) {
		return -EINVAL;
	}

	if (msg_len > MODEM_UPLINK_MSG_SIZE) {
		LOG_ERR("Uplink message size (%d) > buffer size (%d)", msg_len,
			MODEM_UPLINK_MSG_SIZE);
		return -ENOBUFS;
	}

	// Write the hex payload straight into the command rather than via a separate hex buffer,
	// to keep this off the stack of the calling thread.
	char command[MODEM_AT_CMD_BUF_SIZE] = {0};
	size_t len = snprintf(command, sizeof(command), "AT#MSEND=%zu,\"", msg_len);

	// bin2hex() needs room for two characters per byte plus a NUL terminator.
	const size_t hex_len = bin2hex(uplink_msg, msg_len, &command[len], sizeof(command) - len);
	if (hex_len != (2 * msg_len)) {
		return -ENOBUFS;
	}
	len += hex_len;

	if (snprintf(&command[len], sizeof(command) - len, "\"") != 1) {
		return -ENOBUFS;
	}

	// Expecting: #MSEND: <msg_id>\r\nOK
	char response[QUEUE_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	int err = send_at_command_get_response(command, response, sizeof(response));
	if (err != 0) {
		return err;
	}

	// Queued even if the id is missing: do not report it as a failure
	uint32_t id = 0;
	if (parse_msend_value(response, &id) != 0) {
		LOG_WRN("No message id in response: %s", response);
		return -EBADMSG;
	}

	if (msg_id) {
		*msg_id = id;
	}

	return 0;
}

int32_t modem_enable_sent_notification(void)
{
	// Enable the uplink message outcome unsolicited result code (URC).
	return send_at_command_check_ok("AT#MSENT=1");
}

int32_t modem_parse_sent_notification(const char *const response, uint32_t *const msg_id,
				      modem_sent_result_t *const result)
{
	// Expecting: #MSENT: <msg_id>,<result>

	if (!response || !msg_id || !result) {
		return -EINVAL;
	}

	static const char prefix[] = "#MSENT:";
	if (strncmp(response, prefix, sizeof(prefix) - 1) != 0) {
		return -EINVAL;
	}

	const char *p = response + sizeof(prefix) - 1;
	while (*p == ' ') {
		p++;
	}

	uint32_t id = 0;
	uint32_t res = 0;
	if (parse_u32(p, &p, &id) != 0 || *p != ',' || parse_u32(p + 1, &p, &res) != 0) {
		return -EINVAL;
	}

	// Only the line ending may follow
	while (isspace((unsigned char)*p)) {
		p++;
	}
	if (*p != '\0' || res > MODEM_SENT_RESULT_EXPIRED) {
		return -EINVAL;
	}

	*msg_id = id;
	*result = (modem_sent_result_t)res;

	return 0;
}

const char *modem_sent_result_str(const modem_sent_result_t result)
{
	switch (result) {
	case MODEM_SENT_RESULT_SENT:
		return "sent";
	case MODEM_SENT_RESULT_DELETED:
		return "deleted";
	case MODEM_SENT_RESULT_DELETED_IN_FLIGHT:
		return "deleted in flight";
	case MODEM_SENT_RESULT_OVERWRITTEN:
		return "overwritten";
	case MODEM_SENT_RESULT_OVERWRITTEN_IN_FLIGHT:
		return "overwritten in flight";
	case MODEM_SENT_RESULT_EXPIRED:
		return "expired";
	default:
		return "unknown";
	}
}

int32_t modem_get_uplink_queue_count(uint32_t *const count)
{
	if (!count) {
		return -EINVAL;
	}

	// Expecting: #MSEND: <pending_count>\r\nOK
	char response[QUEUE_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	int err = send_at_command_get_response("AT#MSEND?", response, sizeof(response));
	if (err != 0) {
		return err;
	}

	if (parse_msend_value(response, count) != 0) {
		LOG_ERR("Failed to parse queue count from response: %s", response);
		return -EINVAL;
	}

	return 0;
}

int32_t modem_delete_uplink_message(const uint32_t msg_id)
{
	char command[32] = {0};
	snprintf(command, sizeof(command), "AT#MMSGQ=1,%u", msg_id);

	char response[QUEUE_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	if (hyperpulse_lib_send_at_command(command, response, sizeof(response)) != 0) {
		LOG_ERR("AT command failed: %s", command);
		return -EIO;
	}

	// ERROR: not in the queue or already sent
	return strstr(response, "OK") ? 0 : -ENOENT;
}

int32_t modem_clear_uplink_queue(void)
{
	char response[QUEUE_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	return send_at_command_get_response("AT#MMSGQ=0", response, sizeof(response));
}

int32_t modem_print_iccid(void)
{
	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	if (hyperpulse_lib_send_at_command("AT%XICCID", response, sizeof(response)) != 0) {
		LOG_ERR("Failed to send ICCID AT command");
		return -EIO;
	}

	char iccid[ICCID_LEN + 1] = {0};
	if (sscanf(response, "%%XICCID: %" STR(ICCID_LEN) "s", iccid) != 1) {
		return -EINVAL;
	}

	LOG_INF("ICCID: %s", iccid);
	return 0;
}

int32_t modem_set_network_mode(const hyperpulse_lib_mode_t mode)
{
	char command[MODEM_AT_CMD_BUF_SIZE] = {0};

	snprintf(command, ARRAY_SIZE(command) - 1, "AT#MMODE=%d", mode);

	return send_at_command_check_ok(command);
}
