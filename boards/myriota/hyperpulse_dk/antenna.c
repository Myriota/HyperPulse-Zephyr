// Copyright (c) Myriota Pty Ltd
//
// SPDX-License-Identifier: Apache-2.0

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>
LOG_MODULE_REGISTER(board_antenna);

#define AUXANTCFG_ENABLE "AT\%XANTCFG=1"

static void hyperpulse_dk_antenna_init(int ret, void *ctx);
NRF_MODEM_LIB_ON_INIT(hyperpulse_dk_antenna_init_hook, hyperpulse_dk_antenna_init, NULL);

/* Configures the modem antenna (AUX pin) on every boot, so applications do not have to. */
static void hyperpulse_dk_antenna_init(int ret, void *ctx)
{
  ARG_UNUSED(ctx);

  if (ret != 0) {
    return;
  }

  printk("*** Setting antenna configuration for the HyperPulse DK: %s ***\n", AUXANTCFG_ENABLE);
  const int err = nrf_modem_at_printf("%s", AUXANTCFG_ENABLE);
  if (err != 0) {
    LOG_ERR("Failed to set the antenna configuration: %d", err);
  }
}
