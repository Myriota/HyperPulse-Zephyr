/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  main.c
 * @brief Entry point for application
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
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>
#include <zephyr/sys/printk.h>

#include <stdlib.h>

#include <app_version.h>
#include "git_version.h"

#include "configuration.h"
#include "hardware_controls.h"
#include "hyperpulse_antenna_config.h"
#include "hyperpulse_lib.h"
#include "lib_error.h"
#include "location_service.h"
#include "modem.h"
#include "modem_urc.h"
#include "periodic_uplink.h"

LOG_MODULE_REGISTER(demo_app, LOG_LEVEL_INF);

// Signal waiting for a GNSS fix.
static void flash_gnss_wait_led(void)
{
	hardware_control_flash_led(LED_2, 1);
}

// Get a first GNSS fix before starting the message scheduler. Start-up continues without one if
// this fails; the location service logs why. The first uplink requests a new fix.
static void get_initial_fix(void)
{
	const location_request_t request = {.method = LOCATION_METHOD_GNSS,
					    .accuracy = LOCATION_ACCURACY_LOW,
					    .max_age_last_update_s = 0,
					    .timeout_s = LOCATION_SERVICE_FIX_TIMEOUT_S};
	location_info_t location;

	(void)location_service_get_fix(&request, &location, flash_gnss_wait_led);
}

int main(void)
{
	printk("Demo Application: v%s\n", APP_VERSION_STRING);

	// Initialise configuration first, it provides the network mode to start the library in
	config_init();

	const hyperpulse_lib_config_t lib_config = {
		.size = sizeof(hyperpulse_lib_config_t),
		.mode = config_get_network_mode(),
		.antenna = HYPERPULSE_ANTENNA_CONFIG,
	};
	int err = hyperpulse_lib_init(&lib_config);
	if (err != 0) {
		LOG_ERR("Failed to initialise HyperPulse library (err: %d)", err);
		return 0;
	}

	// Route unsolicited modem responses to the URC handlers, and handle library errors
	const hyperpulse_lib_callbacks_t callbacks = {
		.size = sizeof(hyperpulse_lib_callbacks_t),
		.notification = modem_unsolicited_at_response_app_handler,
		.error = lib_error_app_handler,
	};
	err = hyperpulse_lib_register_callbacks(&callbacks);
	if (err != 0) {
		LOG_ERR("Failed to register HyperPulse library callbacks (err: %d)", err);
		return 0;
	}

	// Report the outcome of each queued uplink message, including ones kept over a reset
	if (modem_enable_sent_notification() != 0) {
		LOG_ERR("Failed to enable uplink message sent notifications");
	}

	// Print useful infomation at startup
	modem_print_iccid();

	// Start shell after configuration has been initialised
	if (IS_ENABLED(CONFIG_SHELL_BACKEND_SERIAL)) {
		shell_start(shell_backend_uart_get_ptr());
	}

	// Initialise hardware control
	hardware_control_init();

	// Signal initialising complete
	hardware_control_flash_led(LED_1, 1);

	// Use the library's own GNSS fixes, the demo does not provide a location
	if (location_service_set_source(LOCATION_SOURCE_INTERNAL) != 0) {
		LOG_ERR("Failed to select the internal location source");
	}

	get_initial_fix();

	modem_enable_downlink_message_notification();

	// Start the periodic uplink message scheduler
	periodic_uplink_init_and_start();

	// Signal message scheduler start
	hardware_control_flash_led(LED_1, 2);

	for (;;) {
		k_sleep(K_FOREVER);
	}

	return 0;
}

static void sh_print_app_version(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argv);
	ARG_UNUSED(argc);
	shell_print(sh, "%s", APP_VERSION_STRING);
	return;
}

/* clang-format off */
SHELL_STATIC_SUBCMD_SET_CREATE(
	sub_app,
	SHELL_CMD(version, NULL, "print application version", sh_print_app_version),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);
/* clang-format on */

SHELL_CMD_REGISTER(app, &sub_app, "Application commands", NULL);

static void sh_queue_count(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argv);
	ARG_UNUSED(argc);

	uint32_t count = 0;
	if (modem_get_uplink_queue_count(&count) != 0) {
		shell_error(sh, "Failed to read the uplink queue");
		return;
	}
	shell_print(sh, "%u", count);
}

static void sh_queue_delete(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);

	int err = 0;
	const unsigned long long value = shell_strtoull(argv[1], 10, &err);
	if (err != 0 || value > UINT32_MAX) {
		shell_error(sh, "Usage: queue delete <msg_id>");
		return;
	}

	const uint32_t msg_id = (uint32_t)value;
	err = modem_delete_uplink_message(msg_id);
	if (err == -ENOENT) {
		shell_error(sh, "msg_id %u is not in the uplink queue or is already sent", msg_id);
		return;
	}
	if (err != 0) {
		shell_error(sh, "Failed to delete msg_id %u (err: %d)", msg_id, err);
		return;
	}
	shell_print(sh, "Deleted msg_id %u", msg_id);
}

static void sh_queue_clear(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argv);
	ARG_UNUSED(argc);

	if (modem_clear_uplink_queue() != 0) {
		shell_error(sh, "Failed to clear the uplink queue");
		return;
	}
	shell_print(sh, "Cleared the uplink queue");
}

/* clang-format off */
SHELL_STATIC_SUBCMD_SET_CREATE(
	sub_queue,
	SHELL_CMD(count, NULL, "print the number of messages waiting to be sent", sh_queue_count),
	SHELL_CMD_ARG(delete, NULL, "delete a message from the queue: delete <msg_id>",
		      sh_queue_delete, 2, 0),
	SHELL_CMD(clear, NULL, "delete all messages from the queue", sh_queue_clear),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);
/* clang-format on */

SHELL_CMD_REGISTER(queue, &sub_queue, "Uplink message queue commands", NULL);
