/****************************************************************
 * Copyright (c) 2026, Myriota Pty Ltd, All Rights Reserved
 * @file  location_service.h
 * @brief Location fixes from the HyperPulse library.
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
#ifndef LOCATION_SERVICE_H
#define LOCATION_SERVICE_H

#include <stdint.h>
#include <time.h>

/**
 * @defgroup location_service Location Service
 * @brief Request location fixes from the HyperPulse library and receive the answers.
 *
 * The service owns the location AT commands (AT#MLOCSRC, AT#MLOCATION?) and the
 * #MLOCATION notifications. It does not decide when to ask for a fix or what to do
 * with it; that is up to the caller.
 * @{
 */

/**
 * @brief Fix timeout for a GNSS request, in seconds.
 *
 * Long enough for a cold-start fix with a weak sky view.
 */
#define LOCATION_SERVICE_FIX_TIMEOUT_S 240

/**
 * @brief Location methods for obtaining position
 */
typedef enum {
	LOCATION_METHOD_GNSS /**< Use GNSS to obtain the location. */
} location_method_t;

/**
 * @brief Location sources (AT#MLOCSRC)
 */
typedef enum {
	LOCATION_SOURCE_INTERNAL = 0, /**< The library runs its own GNSS fixes */
	LOCATION_SOURCE_EXTERNAL = 1, /**< The application provides the location */
} location_source_t;

/**
 * @brief Location accuracy levels
 */
typedef enum {
	/** Fix timed out, no location is available. Only reported in location info. */
	LOCATION_ACCURACY_TIMEOUT = -1,
	LOCATION_ACCURACY_LOW,      /**< Low accuracy to save power */
	LOCATION_ACCURACY_BALANCED, /**< Balanced power and accuracy */
	LOCATION_ACCURACY_HIGH      /**< High accuracy, higher power usage */
} location_accuracy_t;

/**
 * @brief Location request parameters
 */
typedef struct {
	location_method_t method;       /**< Location method to use */
	location_accuracy_t accuracy;   /**< Accuracy level for the fix */
	uint32_t timeout_s;             /**< Fix timeout in seconds */
	uint32_t max_age_last_update_s; /**< Maximum age in seconds for last update of specified
					   method and accuracy to be considered valid */
} location_request_t;

/**
 * @brief Geo-location structure
 */
typedef struct {
	int32_t latitude;     /**< Latitude in 0.1 micro-degrees */
	int32_t longitude;    /**< Longitude in 0.1 micro-degrees */
	int32_t elevation_mm; /**< Elevation in millimeters */
} location_position_t;

/**
 * @brief Location info reported by the library
 */
typedef struct {
	/** GNSS fix accuracy, or LOCATION_ACCURACY_TIMEOUT if the fix timed out */
	location_accuracy_t accuracy;
	/** Geo-location coordinates. Not valid if the fix timed out */
	location_position_t position;
	/** Unix Epoch time of location fix. Not valid if the fix timed out */
	time_t timestamp_s;
	/**
	 * If the fix timed out, seconds until the library tries again. 0 for a requested fix; above
	 * 0 for one of the library's own fixes.
	 */
	int32_t next_fix_s;
} location_info_t;

/**
 * @brief Called repeatedly while location_service_get_fix() waits for an answer.
 */
typedef void (*location_service_wait_cb_t)(void);

/**
 * @brief Select where the library gets its location from (AT#MLOCSRC).
 *
 * @param[in] source Location source
 * @return 0 on success, -EIO if the AT command failed.
 */
int location_service_set_source(const location_source_t source);

/**
 * @brief Request a location fix and wait for the answer.
 *
 * The answer is a fix or a timeout. The wait is bounded in case no answer arrives.
 * The answer may have a lower accuracy than requested; it is still a new fix, so it
 * is returned.
 *
 * Only one request may be outstanding at a time.
 *
 * @param[in] request Request parameters
 * @param[out] location The fix, if 0 is returned
 * @param[in] on_wait Called after every 100 ms without an answer, or NULL
 * @return 0 on success, -EINVAL if an argument is NULL, -EIO if the request failed,
 *         -ETIMEDOUT if the fix timed out, or -EAGAIN if no answer arrived.
 */
int location_service_get_fix(const location_request_t *const request,
			     location_info_t *const location, location_service_wait_cb_t on_wait);

/**
 * @brief Handle a #MLOCATION notification from the library.
 *
 * Called by the notification handler. The latest answer is kept for
 * location_service_get_fix(). Timeouts of the library's own fixes are dropped.
 *
 * @param[in] response The notification, starting with "#MLOCATION:"
 */
void location_service_handle_notification(const char *const response);

/**
 * @brief Parse a #MLOCATION notification.
 *
 * @param[in] response The notification
 * @param[out] location Parsed location information
 * @return 0 on success, -EINVAL if an argument is NULL or the notification is malformed.
 */
int location_service_parse_notification(const char *const response,
					location_info_t *const location);

/** @} */ // end of location_service

#endif /* LOCATION_SERVICE_H */
