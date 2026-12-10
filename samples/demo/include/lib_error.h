/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  lib_error.h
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
#ifndef LIB_ERROR_H
#define LIB_ERROR_H

#include "hyperpulse_lib.h"

/**
 * @brief Handle an error reported by the HyperPulse library.
 *
 * Logs the error. After a fatal error the device is reset, to help it recover, but not within
 * an hour of start-up.
 *
 * Registered with the HyperPulse library as the error callback via
 * \p hyperpulse_lib_register_callbacks.
 *
 * @param error  The reported error.
 */
void lib_error_app_handler(const hyperpulse_lib_error_t error);

#endif
