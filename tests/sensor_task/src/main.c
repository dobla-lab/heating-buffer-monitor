/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading.h>
#include <app/simulated_tank.h>

ZBUS_MSG_SUBSCRIBER_DEFINE(reading_listener);
ZBUS_CHAN_ADD_OBS(reading, reading_listener, 0);

/* The next Reading taken after the call, skipping any already queued. */
static struct reading next_reading(void)
{
	const struct zbus_channel *chan;
	struct reading r;

	while (zbus_sub_wait_msg(&reading_listener, &chan, &r, K_NO_WAIT) == 0) {
	}

	zassert_ok(zbus_sub_wait_msg(&reading_listener, &chan, &r,
				     K_SECONDS(CONFIG_APP_READING_INTERVAL_S + 1)),
		   "no Reading published within one interval");
	zassert_equal_ptr(chan, &reading);

	return r;
}

static void assert_temperature(const struct reading *r, enum measuring_point_position position,
			       int16_t centi_celsius)
{
	const struct measuring_point_temperature *t = &r->temperatures[position];

	zassert_true(t->valid, "%s is missing", measuring_point_name(position));
	zassert_equal(t->centi_celsius, centi_celsius, "%s: %d", measuring_point_name(position),
		      t->centi_celsius);
}

static void reset(void *fixture)
{
	ARG_UNUSED(fixture);
	simulated_tank_reset();
}

ZTEST_SUITE(sensor_task, NULL, NULL, reset, NULL, NULL);

ZTEST(sensor_task, test_a_reading_has_all_three_measuring_points)
{
	struct reading r = next_reading();

	assert_temperature(&r, MEASURING_POINT_TOP, 7000);
	assert_temperature(&r, MEASURING_POINT_MIDDLE, 5500);
	assert_temperature(&r, MEASURING_POINT_BOTTOM, 4000);
}

ZTEST(sensor_task, test_a_failed_measuring_point_is_missing_and_the_reading_still_comes)
{
	struct reading r;

	zassert_ok(simulated_tank_fail(MEASURING_POINT_BOTTOM, true));

	r = next_reading();
	zassert_false(r.temperatures[MEASURING_POINT_BOTTOM].valid, "bottom should be missing");
	assert_temperature(&r, MEASURING_POINT_TOP, 7000);
	assert_temperature(&r, MEASURING_POINT_MIDDLE, 5500);

	r = next_reading();
	zassert_false(r.temperatures[MEASURING_POINT_BOTTOM].valid, "bottom stays missing");

	zassert_ok(simulated_tank_fail(MEASURING_POINT_BOTTOM, false));

	r = next_reading();
	assert_temperature(&r, MEASURING_POINT_BOTTOM, 4000);
}

ZTEST(sensor_task, test_a_set_temperature_shows_up_in_the_next_reading)
{
	zassert_ok(simulated_tank_set(MEASURING_POINT_MIDDLE, 5000));

	struct reading r = next_reading();

	assert_temperature(&r, MEASURING_POINT_MIDDLE, 5000);
}
