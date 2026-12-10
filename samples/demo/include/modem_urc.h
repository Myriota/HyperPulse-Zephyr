/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  modem_urc.h
 * @brief Handler for unsolicited modem responses.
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

#ifndef MODEM_URC_H
#define MODEM_URC_H

/**
 * @brief Dispatch an unsolicited modem response to the matching URC handler.
 *
 * Registered with the HyperPulse library as the notification callback via
 * \p hyperpulse_lib_register_callbacks.
 *
 * @param response  Unsolicited modem response in ASCII string format.
 */
void modem_unsolicited_at_response_app_handler(const char *const response);

#endif
