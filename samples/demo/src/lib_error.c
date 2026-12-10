/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  lib_error.c
 * @brief Handle errors reported by the HyperPulse library.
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
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/reboot.h>

#include "lib_error.h"

// Delay before the reset, so that the error is logged first
#define LIB_ERROR_RESET_DELAY_S 1

// Minimum uptime before a reset. Resetting sooner risks a reset loop when a fault persists across
// resets, such as a missing SIM, and leaves no time to reconfigure the device.
#define LIB_ERROR_RESET_MIN_UPTIME_S 3600

LOG_MODULE_REGISTER(demo_lib_error, LOG_LEVEL_INF);

static void reset_work_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	LOG_ERR("Resetting the device after a HyperPulse library fatal error");
	LOG_PANIC();
	sys_reboot(SYS_REBOOT_COLD);
}

static K_WORK_DELAYABLE_DEFINE(reset_work, reset_work_handler);

static const char *fatal_error_to_str(const hyperpulse_lib_error_t error)
{
	switch (error) {
	case HYPERPULSE_LIB_ERROR_FATAL:
		return "modem";
	case HYPERPULSE_LIB_ERROR_FATAL_SIM:
		return "SIM";
	case HYPERPULSE_LIB_ERROR_FATAL_NETWORK:
		return "network";
	default:
		return "unknown";
	}
}

// Runs on the library's thread, which has a small stack: only log and schedule work here.
void lib_error_app_handler(const hyperpulse_lib_error_t error)
{
	// Handle codes by range, as the library may add new codes
	if (error < HYPERPULSE_LIB_ERROR_FATAL) {
		LOG_WRN("HyperPulse library non-fatal error %d", (int)error);
		return;
	}

	LOG_ERR("HyperPulse library fatal %s error %d", fatal_error_to_str(error), (int)error);

	// Reset the device to help it recover, but not before the minimum uptime. Does nothing if a
	// reset is already scheduled, so a pending reset is not pushed later.
	const int64_t uptime_s = k_uptime_seconds();
	const int64_t delay_s =
		MAX(LIB_ERROR_RESET_DELAY_S, LIB_ERROR_RESET_MIN_UPTIME_S - uptime_s);
	k_work_schedule(&reset_work, K_SECONDS(delay_s));
}
