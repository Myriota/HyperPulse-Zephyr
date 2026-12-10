/****************************************************************
 * Copyright (c) 2025-2026, Myriota Pty Ltd, All Rights Reserved
 * @file  modem.h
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
#include <time.h>
#include <stdint.h>

#include "hyperpulse_lib.h"

#ifndef MODEM_H
#define MODEM_H

/**
 * @brief Maximum downlink message size in bytes
 */
#define MODEM_DOWNLINK_MSG_SIZE 250

/**
 * @brief Maximum downlink message length in hexadecimal
 * Note: One byte is represented by two hexadecimal characters
 */
#define MODEM_DOWNLINK_MSG_HEX_SIZE (2 * MODEM_DOWNLINK_MSG_SIZE)

/**
 * @brief Maximum uplink message size in bytes
 */
#define MODEM_UPLINK_MSG_SIZE 250

/**
 * @brief Maximum uplink message length in hexadecimal
 * Note: One byte is represented by two hexadecimal characters
 */
#define MODEM_UPLINK_MSG_HEX_SIZE (2 * MODEM_UPLINK_MSG_SIZE)

/**
 * @brief Maximum buffer size in bytes for storing an AT command
 */
#define MODEM_AT_CMD_BUF_SIZE 550

/**
 * @brief Maximum buffer size in bytes for storing an AT command response
 */
#define MODEM_AT_CMD_RESPONSE_BUF_SIZE 550

/**
 * @brief Function pointer type for handler to process URC Modem Responses.
 * @param response Pointer to the URC response string
 */
typedef void (*process_urc_response_handler)(const char *const response);

/**
 * @brief Enable downlink message notifications.
 * Downlink messages are received as Unsolicited Response Code (URC)
 * and can be retrieved through the notification callback registered with
 * \p hyperpulse_lib_register_callbacks
 * @return 0 on success, negative on failure
 */
int32_t modem_enable_downlink_message_notification(void);

/**
 * @brief Get the received downlink message.
 * @param[in] downlink_message_at_response Pointer to the data retrieved from the URC handler
 * @param[out] downlink_message_hex Downlink message in hexadecimal format, NUL terminated.
 *             Must be at least MODEM_DOWNLINK_MSG_HEX_SIZE + 1 bytes.
 * @param[out] downlink_message_len Length of the received downlink message in bytes
 * @return 0 on success, negative on failure
 */
int modem_get_downlink_message(const char *const downlink_message_at_response,
			       char *downlink_message_hex, uint32_t *downlink_message_len);

/**
 * @brief Schedule a message for the NTN network
 *
 * The library reports the outcome against the returned id in a \#MSENT notification.
 *
 * @param[in] uplink_msg Pointer to the binary data to be sent
 * @param[in] msg_len Length of the data in bytes
 * @param[out] msg_id Id the library assigned to the queued message. May be NULL.
 * @return 0 on success
 * @return -EBADMSG Queued, but the response has no id: msg_id is not set
 * @return Other negative values on failure: the message is not queued
 */
int32_t modem_schedule_uplink_message(const char *const uplink_msg, const size_t msg_len,
				      uint32_t *const msg_id);

/**
 * @brief Outcome of a queued uplink message, reported in a \#MSENT notification
 */
typedef enum {
	/** Sent */
	MODEM_SENT_RESULT_SENT = 0,
	/** Deleted from the queue before it was sent */
	MODEM_SENT_RESULT_DELETED = 1,
	/** Deleted while in flight, so it may have been sent */
	MODEM_SENT_RESULT_DELETED_IN_FLIGHT = 2,
	/** Overwritten by a newer message because the queue was full */
	MODEM_SENT_RESULT_OVERWRITTEN = 3,
	/** Overwritten while in flight, so it may have been sent */
	MODEM_SENT_RESULT_OVERWRITTEN_IN_FLIGHT = 4,
	/** Expired in the queue before it was sent */
	MODEM_SENT_RESULT_EXPIRED = 5,
} modem_sent_result_t;

/**
 * @brief Enable notifications reporting the outcome of each queued uplink message.
 * Notifications are received as Unsolicited Response Code (URC) "#MSENT: <msg_id>,<result>"
 * @return 0 on success, negative on failure
 */
int32_t modem_enable_sent_notification(void);

/**
 * @brief Parse a \#MSENT notification.
 * @param[in] response Pointer to the data retrieved from the URC handler
 * @param[out] msg_id Id of the message, as returned by modem_schedule_uplink_message()
 * @param[out] result Outcome of the message
 * @return 0 on success
 * @return -EINVAL A null argument, a malformed notification or an unknown result
 */
int32_t modem_parse_sent_notification(const char *const response, uint32_t *const msg_id,
				      modem_sent_result_t *const result);

/**
 * @brief Get a printable name for an uplink message outcome.
 * @param[in] result Outcome of the message
 * @return Name of the outcome
 */
const char *modem_sent_result_str(const modem_sent_result_t result);

/**
 * @brief Get the number of user messages waiting in the uplink queue.
 * @param[out] count Number of messages waiting to be sent
 * @return 0 on success, negative on failure
 */
int32_t modem_get_uplink_queue_count(uint32_t *const count);

/**
 * @brief Remove a message from the uplink queue.
 *
 * A message that is in flight may still be sent: the \#MSENT result reports the outcome.
 * @param[in] msg_id Id of the message, as returned by modem_schedule_uplink_message()
 * @return 0 on success
 * @return -ENOENT The message is not in the queue or is already sent
 * @return -EIO The AT command failed
 */
int32_t modem_delete_uplink_message(const uint32_t msg_id);

/**
 * @brief Remove all messages from the uplink queue.
 *
 * A message that is in flight may still be sent: the \#MSENT result reports the outcome.
 * @return 0 on success, negative on failure
 */
int32_t modem_clear_uplink_queue(void);

/**
 * @brief Retrieve the current temperature measured by the modem
 * @param[out] temperature_celsius Pointer to store the temperature in degrees Celsius
 * @return 0 on success
 * @return -EINVAL Invalid argument or parse failure
 * @return -EIO AT command failed or modem returned an unexpected response
 */
int32_t modem_get_temperature_celsius(int8_t *const temperature_celsius);

/**
 * @brief Retrieve the current battery voltage
 * @param[out] voltage_mv Pointer to store the measured battery voltage in millivolts
 * @return 0 on success
 * @return -EINVAL Invalid argument or parse failure
 * @return -EIO AT command failed or modem returned an unexpected response
 */
int32_t modem_get_battery_voltage_mv(uint16_t *const voltage_mv);

/**
 * @brief Retrieve the current system time in seconds
 * @param[out] system_time_s Pointer to store the current system time in seconds since epoch
 * @return 0 on success
 * @return -EINVAL Invalid argument or parse failure
 * @return -EIO AT command failed
 * @return -ENODATA No valid system time yet
 */
int32_t modem_get_system_time_s(time_t *const system_time_s);

/**
 * @brief Print the Integrated Circuit Card Identifier (ICCID) from the USIM.
 * @return 0 on success, negative on failure
 */
int32_t modem_print_iccid(void);

/**
 * @brief Set the HyperPulse library network mode at runtime.
 * @param[in] mode Network mode to switch to
 * @return 0 on success
 * @return -EIO AT command failed
 */
int32_t modem_set_network_mode(const hyperpulse_lib_mode_t mode);

#endif
