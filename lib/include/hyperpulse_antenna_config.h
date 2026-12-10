/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  hyperpulse_antenna_config.h
 * @brief Builds the HyperPulse antenna switch configuration from the board devicetree
 * SPDX-License-Identifier: BSD-3-Clause-Attribution
 *****************************************************************/
#ifndef HYPERPULSE_ANTENNA_CONFIG_H
#define HYPERPULSE_ANTENNA_CONFIG_H

#include <stddef.h>

#include <zephyr/devicetree.h>
#include <zephyr/dt-bindings/gpio/gpio.h>
#include <zephyr/sys/util.h>

#include "hyperpulse_lib.h"

#if DT_NODE_HAS_STATUS(DT_ALIAS(antswitch), okay)

#define HYPERPULSE_ANTENNA_SWITCH_DT_NODE DT_ALIAS(antswitch)

#define HYPERPULSE_ANTENNA_PIN(prop) \
  { \
          .port = DT_PROP(DT_GPIO_CTLR(HYPERPULSE_ANTENNA_SWITCH_DT_NODE, prop), port), \
          .pin = DT_GPIO_PIN(HYPERPULSE_ANTENNA_SWITCH_DT_NODE, prop), \
          .active_low = ((DT_GPIO_FLAGS(HYPERPULSE_ANTENNA_SWITCH_DT_NODE, prop) & \
                                 GPIO_ACTIVE_LOW) != 0), \
  }

#if DT_NODE_HAS_PROP(HYPERPULSE_ANTENNA_SWITCH_DT_NODE, pwr_gpios)
#define HYPERPULSE_ANTENNA_PWR (&(const hyperpulse_lib_antenna_t)HYPERPULSE_ANTENNA_PIN(pwr_gpios))
#else
/** The switch has no power pin */
#define HYPERPULSE_ANTENNA_PWR NULL
#endif

#define HYPERPULSE_ANTENNA_CONFIG \
  (&(const hyperpulse_lib_antenna_config_t){ \
          .ctl = HYPERPULSE_ANTENNA_PIN(ctl_gpios), \
          .pwr = HYPERPULSE_ANTENNA_PWR, \
  })

#else

/** The board has no `antswitch` alias, so there is no antenna switch to drive */
#define HYPERPULSE_ANTENNA_CONFIG NULL

#endif /* DT_NODE_HAS_STATUS(DT_ALIAS(antswitch), okay) */

#endif /* HYPERPULSE_ANTENNA_CONFIG_H */
