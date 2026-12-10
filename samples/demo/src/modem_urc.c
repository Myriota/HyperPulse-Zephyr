/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  modem_urc.c
 * @brief Handle unsolicited modem events (URCs)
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
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "location_service.h"
#include "modem.h"
#include "modem_urc.h"

LOG_MODULE_REGISTER(modem_urc, LOG_LEVEL_INF);

typedef struct {
	const char *const type_str;           ///< URC Response type
	process_urc_response_handler handler; /// Function pointer to process the URC response.
} process_urc_response_entry_t;

// Handler to process Message Received URC Modem responses.
static void process_urc_message_received(const char *const response)
{
	// The size of an incomimg downlink message size.
	uint32_t downlink_message_size = 0;

	// Buffer to store an incoming downlink message in hexadecimal format. Static so as not to
	// take up stack on the notifying thread.
	static char downlink_message_hex[MODEM_DOWNLINK_MSG_HEX_SIZE + 1];

	memset(downlink_message_hex, 0, sizeof(downlink_message_hex));

	int err =
		modem_get_downlink_message(response, downlink_message_hex, &downlink_message_size);
	if (err == 0) {
		LOG_INF("Received DL message (len = %d bytes) : 0x%s\n", downlink_message_size,
			downlink_message_hex);
	} else {
		LOG_ERR("Failed to get downlink message (%d)", err);
	}
	return;
}

// Handler to process uplink message outcome (#MSENT) URC Modem responses.
// Runs on the library's AT host thread: keep it short.
static void process_urc_message_sent(const char *const response)
{
	uint32_t msg_id = 0;
	modem_sent_result_t result = MODEM_SENT_RESULT_SENT;

	int err = modem_parse_sent_notification(response, &msg_id, &result);
	if (err == 0) {
		LOG_INF("Uplink msg_id %u: %s", msg_id, modem_sent_result_str(result));
	} else {
		LOG_ERR("Failed to parse message sent URC modem response (%d)", err);
	}
	return;
}

// Lookup table for processing URC Modem responses.
const process_urc_response_entry_t urc_response_handlers[] = {
	{"#MLOCATION:", location_service_handle_notification},
	{"#MRECV:", process_urc_message_received},
	{"#MSENT:", process_urc_message_sent},
};

#define URC_HANDLERS_TABLE_SIZE (sizeof(urc_response_handlers) / sizeof(urc_response_handlers[0]))

// APP handler to process URC Modem responses is defined by the Application.
void modem_unsolicited_at_response_app_handler(const char *const response)
{
	for (int i = 0; i < URC_HANDLERS_TABLE_SIZE; i++) {
		int type_str_len = strlen(urc_response_handlers[i].type_str);
		if (strncmp(response, urc_response_handlers[i].type_str, type_str_len) == 0) {
			return urc_response_handlers[i].handler(response);
		}
	}

	LOG_WRN("Unknow URC Modem Response: %s", response);
	return;
}
