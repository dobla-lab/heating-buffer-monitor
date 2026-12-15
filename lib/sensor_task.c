/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Sensor task: once the wall clock is synced, takes the temperature at every
 * Measuring Point at each interval mark (a UTC multiple of the interval) and
 * publishes one Reading, stamped with that mark, on the zbus channel
 * `reading`. A Measuring Point whose temperature cannot be taken is missing
 * from the Reading; the Reading is still published.
 */

/* For gmtime_r(). */
#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <time.h>

#include <zephyr/devicetree.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading.h>
#include <app/wall_clock.h>

LOG_MODULE_REGISTER(sensor_task, LOG_LEVEL_INF);

#define IS_AT(node, pos) +(DT_ENUM_IDX(node, position) == (pos))
#define COUNT_AT(pos) (0 DT_FOREACH_STATUS_OKAY_VARGS(heating_measuring_point, IS_AT, pos))

BUILD_ASSERT(COUNT_AT(MEASURING_POINT_TOP) == 1,
	     "devicetree needs exactly one heating,measuring-point with position \"top\"");
BUILD_ASSERT(COUNT_AT(MEASURING_POINT_MIDDLE) == 1,
	     "devicetree needs exactly one heating,measuring-point with position \"middle\"");
BUILD_ASSERT(COUNT_AT(MEASURING_POINT_BOTTOM) == 1,
	     "devicetree needs exactly one heating,measuring-point with position \"bottom\"");

#define SENSOR_AT_POSITION(node)                                                                   \
	[DT_ENUM_IDX(node, position)] = DEVICE_DT_GET(DT_PHANDLE(node, sensor)),

static const struct device *const sensors[MEASURING_POINT_COUNT] = {
	DT_FOREACH_STATUS_OKAY(heating_measuring_point, SENSOR_AT_POSITION)};

/* Milli-°C to centi-°C, rounded to nearest; false if it does not fit. */
static bool milli_to_centi(int64_t milli, int16_t *centi)
{
	int64_t rounded = (milli >= 0) ? (milli + 5) / 10 : (milli - 5) / 10;

	if (rounded < INT16_MIN || rounded > INT16_MAX) {
		return false;
	}
	*centi = (int16_t)rounded;
	return true;
}

static struct measuring_point_temperature take_temperature(enum measuring_point_position position)
{
	const struct device *dev = sensors[position];
	struct measuring_point_temperature t = {0};
	struct sensor_value value;
	int rc;

	if (!device_is_ready(dev)) {
		LOG_WRN("%s: sensor %s not ready", measuring_point_name(position), dev->name);
		return t;
	}

	rc = sensor_sample_fetch(dev);
	if (rc == 0) {
		rc = sensor_channel_get(dev, SENSOR_CHAN_AMBIENT_TEMP, &value);
	}
	if (rc != 0) {
		LOG_WRN("%s: no temperature (%d)", measuring_point_name(position), rc);
		return t;
	}

	t.valid = milli_to_centi(sensor_value_to_milli(&value), &t.centi_celsius);
	if (!t.valid) {
		LOG_WRN("%s: temperature out of range", measuring_point_name(position));
	}
	return t;
}

static void log_reading(const struct reading *r)
{
	char text[96];
	size_t len = 0;

	for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
		const struct measuring_point_temperature *t = &r->temperatures[i];
		const char *sep = (i == 0) ? "" : ", ";

		if (t->valid) {
			int abs_centi = abs(t->centi_celsius);

			len += snprintk(text + len, sizeof(text) - len, "%s%s %s%d.%02d °C", sep,
					measuring_point_name(i), (t->centi_celsius < 0) ? "-" : "",
					abs_centi / 100, abs_centi % 100);
		} else {
			len += snprintk(text + len, sizeof(text) - len, "%s%s missing", sep,
					measuring_point_name(i));
		}
	}

	time_t t = (time_t)r->timestamp;
	struct tm utc;

	gmtime_r(&t, &utc);
	LOG_INF("Reading at %02d:%02d:%02d UTC: %s", utc.tm_hour, utc.tm_min, utc.tm_sec, text);
}

/*
 * The interval mark (UTC seconds) of the next Reading: the first one after
 * now_ms, except that last_mark is not taken twice when a resync set the clock
 * back by less than an interval. A clock set back further is followed.
 */
static int64_t next_mark(int64_t now_ms, int64_t last_mark)
{
	const int64_t interval_ms = (int64_t)CONFIG_APP_READING_INTERVAL_S * MSEC_PER_SEC;
	int64_t mark = (now_ms / interval_ms + 1) * interval_ms / MSEC_PER_SEC;

	if (mark == last_mark) {
		mark += CONFIG_APP_READING_INTERVAL_S;
	}
	return mark;
}

static void sensor_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	int64_t last_mark = 0;

	LOG_INF("waiting for the wall clock");
	(void)wall_clock_wait_synced(K_FOREVER);

	while (true) {
		struct reading r;
		int rc;

		r.timestamp = next_mark(wall_clock_now_ms(), last_mark);
		last_mark = r.timestamp;
		k_sleep(K_MSEC(MAX(r.timestamp * MSEC_PER_SEC - wall_clock_now_ms(), 0)));

		for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
			r.temperatures[i] = take_temperature(i);
		}

		log_reading(&r);
		rc = zbus_chan_pub(&reading, &r, K_SECONDS(1));
		if (rc != 0) {
			LOG_ERR("publishing the Reading failed (%d)", rc);
		}
	}
}

K_THREAD_DEFINE(sensor_task_thread, CONFIG_APP_SENSOR_TASK_STACK_SIZE, sensor_task, NULL, NULL,
		NULL, CONFIG_APP_SENSOR_TASK_PRIORITY, 0, 0);
