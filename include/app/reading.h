/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_READING_H_
#define APP_READING_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/zbus/zbus.h>

#include <app/measuring_point.h>

/* The temperature taken at one Measuring Point; valid is false when it is missing. */
struct measuring_point_temperature {
	int16_t centi_celsius;
	bool valid;
};

/*
 * A Reading: the temperatures at all Measuring Points, indexed by position, and
 * the wall-clock moment they were taken.
 */
struct reading {
	/* UTC, in seconds since the Unix epoch. */
	int64_t timestamp;
	struct measuring_point_temperature temperatures[MEASURING_POINT_COUNT];
};

/* The sensor task publishes one Reading on this channel per interval. */
ZBUS_CHAN_DECLARE(reading);

#endif /* APP_READING_H_ */
