/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  hyperpulse_lib.h
 * @brief Myriota HyperPulse™ Library API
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
#ifndef HYPERPULSE_LIB_H
#define HYPERPULSE_LIB_H

/********************************************
 * Includes
 *********************************************/

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup hyperpulse_lib_api_group HyperPulse™ library API
 * This is the group of APIs supported by Myriota HyperPulse™ library.
 * @{
 */

/********************************************
 * Type Definitions
 *********************************************/
typedef enum {
  HYPERPULSE_LIB_MODE_DISABLED = 0, /**< No network activity */
  HYPERPULSE_LIB_MODE_NTN = 1, /**< Non-Terrestrial Network only */
  /* 2 is reserved for internal use */
  HYPERPULSE_LIB_MODE_HYBRID = 3, /**< Hybrid NTN and TN, with automatic network selection */
} hyperpulse_lib_mode_t;

typedef struct {
  uint8_t port; /**< Port number of the pin */
  uint8_t pin; /**< Pin number within the port */
  bool active_low; /**< Pin is active when driven low */
} hyperpulse_lib_antenna_t;

typedef struct {
  hyperpulse_lib_antenna_t ctl; /**< Control pin configuration */
  const hyperpulse_lib_antenna_t
          *pwr; /**< Power pin configuration. Set to NULL if the switch has no power pin */
} hyperpulse_lib_antenna_config_t;

/**
 * @brief Library configuration passed to hyperpulse_lib_init().
 */
typedef struct {
  size_t size; /**< Must be sizeof(hyperpulse_lib_config_t), or hyperpulse_lib_init() fails */
  hyperpulse_lib_mode_t mode; /**< Initial network mode */
  const hyperpulse_lib_antenna_config_t *antenna; /**< Antenna switch configuration, or NULL if the
                                                     board has no antenna switch */
} hyperpulse_lib_config_t;

/**
 * @brief APP defined notification function that library uses to send
 * unsolicited modem response.
 *
 * @param response  Unsolicited modem response in ASCII string format.
 */
typedef void (*hyperpulse_lib_notification_t)(const char *const response);

/**
 * @brief Errors the library reports through the error callback.
 *
 * Error codes are organised into ranges:
 * 0-999: Non-fatal errors. The range is reserved for future use.
 * 1000+: Fatal errors: a fault the library could not clear where it happened.
 *
 * Reporting an error does not stop the library. After a fatal error it attempts to recover by
 * itself, by restarting the modem, retrying or switching network, so the APP need not act. The
 * errors are for logging and diagnostics. An APP may choose to reset the device if fatal errors
 * keep repeating, but no single report requires it.
 *
 * New codes may be added in later releases. Handle a code you do not recognise by its range.
 */
typedef enum {
  HYPERPULSE_LIB_ERROR_FATAL = 1000, /**< Modem related fatal error  */
  HYPERPULSE_LIB_ERROR_FATAL_SIM = 1001, /**< SIM card related fatal error */
  HYPERPULSE_LIB_ERROR_FATAL_NETWORK = 1002, /**< Network related fatal error */
} hyperpulse_lib_error_t;

/**
 * @brief APP defined function that library uses to report an error.
 *
 * @param error  The error that occurred. One of the @ref hyperpulse_lib_error_t values.
 */
typedef void (*hyperpulse_lib_error_handler_t)(const hyperpulse_lib_error_t error);

/**
 * @brief Callbacks the library uses to notify the APP.
 *
 */
typedef struct {
  size_t size; /**< Must be sizeof(hyperpulse_lib_callbacks_t), or registration fails */
  hyperpulse_lib_notification_t
          notification; /**< Unsolicited response callback. Called from the
                         * library's internal thread context with minimalistic stack. Keep the
                         * handler short: responses arriving while it runs are buffered, and once
                         * the buffer is full the oldest waiting response is dropped. */
  hyperpulse_lib_error_handler_t
          error; /**< Library error callback. Called from the library's internal thread context with
                  * minimalistic stack. Keep the handler short: errors reported while it runs are
                  * queued, and once the queue is full the oldest waiting error is dropped. */
} hyperpulse_lib_callbacks_t;

/********************************************
 * Library APIs
 *********************************************/

/**
 * @brief Initialise the Myriota HyperPulse™ library.
 *
 * @param config Library configuration
 * @return 0 on success, error code on failure.
 */
int32_t hyperpulse_lib_init(const hyperpulse_lib_config_t *const config);

/**
 * @brief Return status of Myriota HyperPulse™ library initialisation.
 * @return true on successful initialisation, false on failure or fault state.
 */
bool hyperpulse_lib_is_initialised(void);

/**
 * @brief Send AT command in ASCII format to the modem and
 * receive ASCII response in buffer of specified length.

 * @param cmd             AT command string buffer in ASCII format.
 * @param[out] response   Buffer to receive modem response into.
 * @param response_len    Byte length of provided response buffer.
 * @return 0 on success, error code on failure.
 */
int32_t hyperpulse_lib_send_at_command(
        const char *const cmd, char *const response, size_t response_len);

/**
 * @brief Register the callbacks the library uses to notify the APP.
 *
 * @param callbacks The callbacks to register. Pass NULL to clear all callbacks.
 * @return 0 on success, error code on failure.
 */
int32_t hyperpulse_lib_register_callbacks(const hyperpulse_lib_callbacks_t *const callbacks);

/** @} */ // end of hyperpulse_lib_api_group

#ifdef __cplusplus
}
#endif

#endif // HYPERPULSE_LIB_H
