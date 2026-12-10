/****************************************************************
 * Copyright (c) 2025, Myriota Pty Ltd, All Rights Reserved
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
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "modem.h"
#include "hyperpulse_lib.h"

LOG_MODULE_REGISTER(modem, LOG_LEVEL_INF);

#define STR_HELPER(x) #x
#define STR(x)        STR_HELPER(x)

#define ICCID_LEN 20

static int send_at_command_check_ok(const char *cmd)
{
	char response[MODEM_AT_CMD_RESPONSE_BUF_SIZE] = {0};
	hyperpulse_lib_send_at_command(cmd, response, sizeof(response));

	if (strstr(response, "OK") == NULL) {
		LOG_ERR("AT command failed: %s", cmd);
		return -EIO;
	}

	return 0;
}

int32_t modem_enable_downlink_message_notification(void)
{
	// Enable downlink message notification unsolicited result code (URC).
	return send_at_command_check_ok("AT#MRECV=1");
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
