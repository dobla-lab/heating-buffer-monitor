/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include <app/simulated_tank.h>

static int16_t temperature_at(enum measuring_point_position position)
{
	int16_t centi_celsius;

	zassert_ok(simulated_tank_temperature(position, &centi_celsius));
	return centi_celsius;
}

static void reset(void *fixture)
{
	ARG_UNUSED(fixture);
	simulated_tank_reset();
}

ZTEST_SUITE(simulated_tank, NULL, NULL, reset, NULL, NULL);

ZTEST(simulated_tank, test_starts_at_70_55_40_degrees)
{
	zassert_equal(temperature_at(MEASURING_POINT_TOP), 7000);
	zassert_equal(temperature_at(MEASURING_POINT_MIDDLE), 5500);
	zassert_equal(temperature_at(MEASURING_POINT_BOTTOM), 4000);
}

ZTEST(simulated_tank, test_set_changes_only_that_measuring_point)
{
	zassert_ok(simulated_tank_set(MEASURING_POINT_MIDDLE, 5000));

	zassert_equal(temperature_at(MEASURING_POINT_MIDDLE), 5000);
	zassert_equal(temperature_at(MEASURING_POINT_TOP), 7000);
	zassert_equal(temperature_at(MEASURING_POINT_BOTTOM), 4000);
}

ZTEST(simulated_tank, test_set_rejects_an_unknown_position)
{
	zassert_equal(simulated_tank_set(MEASURING_POINT_COUNT, 5000), -EINVAL);
}

ZTEST(simulated_tank, test_a_failed_measuring_point_gives_eio_until_switched_off)
{
	int16_t centi_celsius;

	zassert_ok(simulated_tank_fail(MEASURING_POINT_BOTTOM, true));

	zassert_equal(simulated_tank_temperature(MEASURING_POINT_BOTTOM, &centi_celsius), -EIO);
	zassert_equal(simulated_tank_temperature(MEASURING_POINT_BOTTOM, &centi_celsius), -EIO,
		      "stays failed");
	zassert_equal(temperature_at(MEASURING_POINT_TOP), 7000);

	zassert_ok(simulated_tank_fail(MEASURING_POINT_BOTTOM, false));

	zassert_equal(temperature_at(MEASURING_POINT_BOTTOM), 4000);
}

ZTEST(simulated_tank, test_set_on_a_failed_measuring_point_shows_once_switched_off)
{
	int16_t centi_celsius;

	zassert_ok(simulated_tank_fail(MEASURING_POINT_MIDDLE, true));
	zassert_ok(simulated_tank_set(MEASURING_POINT_MIDDLE, 5000));
	zassert_equal(simulated_tank_temperature(MEASURING_POINT_MIDDLE, &centi_celsius), -EIO);

	zassert_ok(simulated_tank_fail(MEASURING_POINT_MIDDLE, false));

	zassert_equal(temperature_at(MEASURING_POINT_MIDDLE), 5000);
}
