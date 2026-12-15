/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <app/wall_clock.h>

/* 2026-12-15 08:04:00 UTC at uptime 0, as far as the fake time source is concerned. */
#define BOOT_UTC_MS 1797321840000LL

/* The third answer is 5 s ahead: the clock drifted, and the resync must correct it. */
#define DRIFT_MS 5000

#define MAX_CALLS 8

static int64_t call_uptime_ms[MAX_CALLS];
static atomic_t calls;

/*
 * The fake time source: the first query fails, as if the network were not up
 * yet; every later one gives the UTC time.
 */
int wall_clock_source_query(struct timespec *now)
{
	int64_t uptime_ms = k_uptime_get();
	int n = atomic_inc(&calls);
	int64_t utc_ms = BOOT_UTC_MS + uptime_ms + ((n >= 2) ? DRIFT_MS : 0);

	if (n < MAX_CALLS) {
		call_uptime_ms[n] = uptime_ms;
	}
	if (n == 0) {
		return -ETIMEDOUT;
	}
	now->tv_sec = utc_ms / MSEC_PER_SEC;
	now->tv_nsec = (utc_ms % MSEC_PER_SEC) * NSEC_PER_MSEC;
	return 0;
}

static void assert_about(int64_t actual_ms, int64_t expected_ms, const char *what)
{
	zassert_within(actual_ms, expected_ms, 10, "%s: %lld ms, expected %lld ms", what,
		       (long long)actual_ms, (long long)expected_ms);
}

/*
 * The wall clock thread starts at boot and the tests follow its life, so they
 * run in order. Zephyr's ztest build resets the realtime clock after every
 * test (lib/os/clock.c), so each test checks the clock it set itself.
 */
ZTEST_SUITE(wall_clock, NULL, NULL, NULL, NULL, NULL);

ZTEST(wall_clock, test_1_a_failed_sync_is_retried_and_then_the_wall_clock_shows_utc)
{
	zassert_ok(wall_clock_wait_synced(K_SECONDS(CONFIG_APP_WALL_CLOCK_RETRY_S + 1)));

	zassert_true(atomic_get(&calls) >= 2, "one failed query, one that synced");
	assert_about(call_uptime_ms[1] - call_uptime_ms[0],
		     CONFIG_APP_WALL_CLOCK_RETRY_S * MSEC_PER_SEC, "retry interval");
	assert_about(wall_clock_now_ms(), BOOT_UTC_MS + k_uptime_get(), "wall clock");
}

ZTEST(wall_clock, test_2_the_wall_clock_resyncs_daily)
{
	k_sleep(K_SECONDS(CONFIG_APP_WALL_CLOCK_RESYNC_S + 1));

	zassert_equal(atomic_get(&calls), 3, "exactly one resync in a day");
	assert_about(call_uptime_ms[2] - call_uptime_ms[1],
		     (int64_t)CONFIG_APP_WALL_CLOCK_RESYNC_S * MSEC_PER_SEC, "resync interval");
	assert_about(wall_clock_now_ms(), BOOT_UTC_MS + k_uptime_get() + DRIFT_MS,
		     "wall clock after the resync");
}
