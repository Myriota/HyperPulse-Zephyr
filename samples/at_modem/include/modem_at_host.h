/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  modem_at_host.h
 * @brief AT Host Interface for the HyperPulse library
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
#ifndef MODEM_AT_HOST_H
#define MODEM_AT_HOST_H

#include "hyperpulse_lib.h"

/**
 * @brief Initialize the AT host interface.
 *
 * Sets up the AT host interface, UART configuration, RX handling,
 * and prepares the interface to process AT commands and responses.
 *
 * @return  0        Initialization successful.
 * @return -EFAULT   UART setup failed.
 * @return -EINVAL   Invalid configuration detected.
 */
int modem_at_host_init(void);

/**
 * @brief Write an unsolicited modem response to the AT host UART.
 *
 * Registered with the HyperPulse library as the notification callback via
 * \p hyperpulse_lib_register_callbacks.
 *
 * @param data  Unsolicited modem response in ASCII string format.
 */
void modem_unsolicited_at_response_app_handler(const char *const data);

/**
 * @brief Error callback handler: translates a HyperPulse library error into a \p #MERROR URC
 *        for the AT host.
 *
 * Writes the URC to the AT host UART. The URC has the form \p "#MERROR: <error>", where
 * \p <error> is the \p hyperpulse_lib_error_t value. The host decides how to act on it.
 *
 * Registered with the HyperPulse library as the error callback via
 * \p hyperpulse_lib_register_callbacks.
 *
 * @param error  The reported error.
 */
void modem_lib_error_app_handler(const hyperpulse_lib_error_t error);

#endif
