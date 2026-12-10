/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  configuration.c
 * @brief Configuration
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
#include <zephyr/fs/fs.h>
#include <zephyr/fs/littlefs.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/shell/shell.h>

#include <string.h>

#include "configuration.h"
#include "modem.h"
#include "periodic_uplink.h"

LOG_MODULE_REGISTER(configuration, LOG_LEVEL_INF);

#define CONFIG_SETT_KEY        "myriota"
#define CONFIG_SETT_MSG_PERIOD "period"
#define CONFIG_SETT_GNSS_FIX   "gnss_fix"
#define CONFIG_SETT_NET_MODE   "net_mode"

#define NETWORK_MODE_NAME_NTN    "ntn"
#define NETWORK_MODE_NAME_HYBRID "hybrid"

// Defaults used until a value is saved; the shell help reports them from these definitions
#define DEFAULT_MSG_PERIOD_SECS 3600
#define DEFAULT_GNSS_FIX        0

#ifdef CONFIG_HYPERPULSE_SAMPLE_DEFAULT_MODE_HYBRID
#define DEFAULT_NETWORK_MODE      HYPERPULSE_LIB_MODE_HYBRID
#define DEFAULT_NETWORK_MODE_NAME NETWORK_MODE_NAME_HYBRID
#else
#define DEFAULT_NETWORK_MODE      HYPERPULSE_LIB_MODE_NTN
#define DEFAULT_NETWORK_MODE_NAME NETWORK_MODE_NAME_NTN
#endif

#define STORAGE_PARTITION    storage_partition
#define STORAGE_PARTITION_ID FIXED_PARTITION_ID(STORAGE_PARTITION)

// The below variables are configurable through the shell interface
static uint32_t tx_msg_period = DEFAULT_MSG_PERIOD_SECS;
static bool enable_gnss_fix = DEFAULT_GNSS_FIX;
static hyperpulse_lib_mode_t network_mode = DEFAULT_NETWORK_MODE;

// Shell argument for each network mode, indexed by hyperpulse_lib_mode_t. Values the library does
// not offer, such as the reserved 2, have no name.
static const char *const network_mode_names[] = {
	[HYPERPULSE_LIB_MODE_DISABLED] = "disabled",
	[HYPERPULSE_LIB_MODE_NTN] = NETWORK_MODE_NAME_NTN,
	[HYPERPULSE_LIB_MODE_HYBRID] = NETWORK_MODE_NAME_HYBRID,
};

static K_MUTEX_DEFINE(config_mutex);

static bool network_mode_is_valid(const hyperpulse_lib_mode_t mode)
{
	return ((unsigned int)mode < ARRAY_SIZE(network_mode_names)) &&
	       (network_mode_names[mode] != NULL);
}

static int config_save_value(const char *sub_key, const void *data, size_t len)
{
	char key[32];
	snprintf(key, sizeof(key), "%s/%s", CONFIG_SETT_KEY, sub_key);

	int err = settings_save_one(key, data, len);
	if (err != 0) {
		LOG_ERR("Failed to save key %s (error: %d)", key, err);
		return err;
	}

	return 0;
}

uint32_t config_get_uplink_message_period(void)
{
	uint32_t period;

	k_mutex_lock(&config_mutex, K_FOREVER);
	period = tx_msg_period;
	k_mutex_unlock(&config_mutex);

	return period;
}

bool config_get_enable_gnss_state(void)
{
	bool enable;

	k_mutex_lock(&config_mutex, K_FOREVER);
	enable = enable_gnss_fix;
	k_mutex_unlock(&config_mutex);

	return enable;
}

hyperpulse_lib_mode_t config_get_network_mode(void)
{
	hyperpulse_lib_mode_t mode;

	k_mutex_lock(&config_mutex, K_FOREVER);
	mode = network_mode;
	k_mutex_unlock(&config_mutex);

	return mode;
}

static int config_set_tx_message_period(const uint32_t period)
{
	int err = config_save_value(CONFIG_SETT_MSG_PERIOD, &period, sizeof(period));
	if (err != 0) {
		return err;
	}

	k_mutex_lock(&config_mutex, K_FOREVER);
	tx_msg_period = period;
	k_mutex_unlock(&config_mutex);

	if (period > 0) {
		periodic_uplink_update_period(period);
	} else {
		periodic_uplink_stop();
	}

	return 0;
}

static int config_set_enable_gnss_state(bool enable)
{
	int err = config_save_value(CONFIG_SETT_GNSS_FIX, &enable, sizeof(enable));
	if (err != 0) {
		return err;
	}

	k_mutex_lock(&config_mutex, K_FOREVER);
	enable_gnss_fix = enable;
	k_mutex_unlock(&config_mutex);

	return 0;
}

static int config_set_network_mode(const hyperpulse_lib_mode_t mode)
{
	// Apply the mode to the running library first so an invalid mode is never saved
	int err = modem_set_network_mode(mode);
	if (err != 0) {
		return err;
	}

	// The library now runs in the new mode, so report it even if saving fails
	k_mutex_lock(&config_mutex, K_FOREVER);
	network_mode = mode;
	k_mutex_unlock(&config_mutex);

	err = config_save_value(CONFIG_SETT_NET_MODE, &mode, sizeof(mode));
	if (err != 0) {
		LOG_WRN("Network mode %s applied but not saved, it reverts on reboot",
			network_mode_names[mode]);
		return err;
	}

	return 0;
}

// Read a saved value of exactly len bytes, so a short or empty record never leaves data partly set
static int config_read_value(const char *setting, size_t length, settings_read_cb read_cb,
			     void *cb_arg, void *data, size_t len)
{
	if (length != len) {
		LOG_WRN("Ignoring saved %s of %zu bytes, expected %zu", setting, length, len);
		return -EINVAL;
	}

	ssize_t rc = read_cb(cb_arg, data, len);
	if (rc < 0) {
		return (int)rc;
	}

	if ((size_t)rc != len) {
		LOG_WRN("Ignoring saved %s, read %zd of %zu bytes", setting, rc, len);
		return -EINVAL;
	}

	return 0;
}

static int myriota_settings_set(const char *setting, size_t length, settings_read_cb read_cb,
				void *cb_arg)
{
	int err = 0;
	const char *next;

	if (settings_name_steq(setting, CONFIG_SETT_MSG_PERIOD, &next)) {
		uint32_t period;

		err = config_read_value(setting, length, read_cb, cb_arg, &period, sizeof(period));
		if (err != 0) {
			return err;
		}

		tx_msg_period = period;
		return 0;

	} else if (settings_name_steq(setting, CONFIG_SETT_GNSS_FIX, &next)) {
		bool enable;

		err = config_read_value(setting, length, read_cb, cb_arg, &enable, sizeof(enable));
		if (err != 0) {
			return err;
		}

		enable_gnss_fix = enable;
		return 0;

	} else if (settings_name_steq(setting, CONFIG_SETT_NET_MODE, &next)) {
		hyperpulse_lib_mode_t mode;

		err = config_read_value(setting, length, read_cb, cb_arg, &mode, sizeof(mode));
		if (err != 0) {
			return err;
		}

		if (!network_mode_is_valid(mode)) {
			LOG_WRN("Ignoring invalid saved network mode %d", mode);
			return 0;
		}

		network_mode = mode;
		return 0;
	}

	return -ENOENT;
}

static struct settings_handler myriota_conf = {
	.name = "myriota",
	.h_set = myriota_settings_set,
};

int config_init(void)
{
	FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(cstorage);

	static struct fs_mount_t littlefs_mnt = {.type = FS_LITTLEFS,
						 .fs_data = &cstorage,
						 .storage_dev = (void *)STORAGE_PARTITION_ID,
						 .mnt_point = "/edge"};

	int err = fs_mount(&littlefs_mnt);
	if (err != 0) {
		LOG_ERR("Failed to mount littlefs (error: %d)", err);
	}

	err = settings_subsys_init();
	if (err != 0) {
		LOG_ERR("Settings subsystem init failed (err %d)", err);
		return err;
	}

	err = settings_register(&myriota_conf);
	if (err != 0) {
		LOG_ERR("Settings handler registration failed (err %d)", err);
		return err;
	}

	err = settings_load();
	if (err != 0) {
		LOG_ERR("Failed to load settings (err %d)", err);
		return err;
	}

	LOG_INF("Configuration initialized: period=%u s, GNSS=%s, network mode=%s", tx_msg_period,
		enable_gnss_fix ? "enabled" : "disabled", network_mode_names[network_mode]);

	return 0;
}

static void sh_config_period(const struct shell *sh, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_print(sh, "%u", config_get_uplink_message_period());
		return;
	}

	if (argc == 2) {
		uint32_t period = strtoul(argv[1], NULL, 10);
		if (config_set_tx_message_period(period) == 0) {
			shell_print(sh, "OK");
		}
		return;
	}

	shell_error(sh, "Usage: cfg period [seconds]");
}

static void sh_config_gnss_fix(const struct shell *sh, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_print(sh, "%s", (config_get_enable_gnss_state() ? "enabled" : "disabled"));
		return;
	}

	if (argc == 2) {
		int val = strtol(argv[1], NULL, 10);
		if (val != true && val != false) {
			shell_error(sh, "Value must be 0 or 1");
			return;
		}

		if (config_set_enable_gnss_state(val) == 0) {
			shell_print(sh, "OK");
		}
		return;
	}

	shell_error(sh, "Usage: cfg gnss_fix [0|1]");
}

static void sh_config_network_mode(const struct shell *sh, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_print(sh, "%s", network_mode_names[config_get_network_mode()]);
		return;
	}

	if (argc == 2) {
		for (size_t i = 0; i < ARRAY_SIZE(network_mode_names); i++) {
			if ((network_mode_names[i] != NULL) &&
			    (strcmp(argv[1], network_mode_names[i]) == 0)) {
				if (config_set_network_mode((hyperpulse_lib_mode_t)i) == 0) {
					shell_print(sh, "OK");
				}
				return;
			}
		}
	}

	shell_error(sh, "Usage: cfg mode [disabled|ntn|hybrid]");
}

/* clang-format off */
SHELL_STATIC_SUBCMD_SET_CREATE(sub_cfg,
	SHELL_CMD(period, NULL,
		"Get/set message schedule period in seconds (default: "
		STRINGIFY(DEFAULT_MSG_PERIOD_SECS) ")",
		sh_config_period),
	SHELL_CMD(gnss_fix, NULL,
		"Get/set GNSS fix enable state (0=disable, 1=enable, default: "
		STRINGIFY(DEFAULT_GNSS_FIX) ")",
		sh_config_gnss_fix),
	SHELL_CMD(mode, NULL,
		"Get/set network mode: disabled, ntn or hybrid (default: "
		DEFAULT_NETWORK_MODE_NAME ")",
		sh_config_network_mode),
	SHELL_SUBCMD_SET_END
);
/* clang-format on */

SHELL_CMD_REGISTER(cfg, &sub_cfg, "Configuration commands", NULL);
