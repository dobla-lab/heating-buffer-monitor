/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading.h>
#include <app/simulated_tank.h>
#include <app/wall_clock.h>

ZBUS_MSG_SUBSCRIBER_DEFINE(reading_listener);
ZBUS_CHAN_ADD_OBS(reading, reading_listener, 0);

/* 2026-12-15 08:03:57 UTC at uptime 0, as far as the fake time source is concerned. */
#define BOOT_UTC_MS 1797321837000LL

static int64_t synced_at_uptime_ms = -1;

/*
 * The fake time source: the first query fails, as if the network were not up
 * yet, so the wall clock syncs only at the retry, 30 s after boot.
 */
int wall_clock_source_query(struct timespec *now)
{
	static int calls;
	int64_t uptime_ms = k_uptime_get();
	int64_t utc_ms = BOOT_UTC_MS + uptime_ms;

	if (calls++ == 0) {
		return -ETIMEDOUT;
	}
	if (synced_at_uptime_ms < 0) {
		synced_at_uptime_ms = uptime_ms;
	}
	now->tv_sec = utc_ms / MSEC_PER_SEC;
	now->tv_nsec = (utc_ms % MSEC_PER_SEC) * NSEC_PER_MSEC;
	return 0;
}

/* The first two Readings since boot, and when the first one came. */
struct sensor_task_fixture {
	struct reading first, second;
	int64_t first_at_uptime_ms;
};

/*
 * Before any test: ztest resets the realtime clock after each test
 * (lib/os/clock.c), so only here does the wall clock still show the time it
 * was synced to.
 */
static void *take_first_readings(void)
{
	static struct sensor_task_fixture f;
	const struct zbus_channel *chan;
	k_timeout_t wait = K_SECONDS(CONFIG_APP_WALL_CLOCK_RETRY_S + 2 * CONFIG_APP_READING_INTERVAL_S);

	zassert_ok(zbus_sub_wait_msg(&reading_listener, &chan, &f.first, wait), "no first Reading");
	f.first_at_uptime_ms = k_uptime_get();
	zassert_ok(zbus_sub_wait_msg(&reading_listener, &chan, &f.second,
				     K_SECONDS(CONFIG_APP_READING_INTERVAL_S + 1)),
		   "no second Reading");
	return &f;
}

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

static void reset_tank(void *fixture)
{
	ARG_UNUSED(fixture);
	simulated_tank_reset();
}

ZTEST_SUITE(sensor_task, NULL, take_first_readings, reset_tank, NULL, NULL);

ZTEST_F(sensor_task, test_no_reading_is_taken_before_the_wall_clock_is_synced)
{
	zassert_true(synced_at_uptime_ms >= 0, "the wall clock never synced");
	zassert_true(fixture->first_at_uptime_ms > synced_at_uptime_ms,
		     "first Reading at %lld ms, sync at %lld ms",
		     (long long)fixture->first_at_uptime_ms, (long long)synced_at_uptime_ms);
}

ZTEST_F(sensor_task, test_readings_are_stamped_with_the_interval_marks_after_the_sync)
{
	/* Synced at about 08:04:27 UTC, so the first 10 s mark is 08:04:30. */
	zassert_equal(fixture->first.timestamp, 1797321870LL, "first Reading at %lld",
		      (long long)fixture->first.timestamp);
	zassert_equal(fixture->second.timestamp, 1797321880LL, "second Reading at %lld",
		      (long long)fixture->second.timestamp);
}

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
