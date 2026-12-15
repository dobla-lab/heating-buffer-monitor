/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Wall clock: a thread asks the time source for UTC, retrying until it
 * answers, sets the system's realtime clock from it, and asks again a day
 * later.
 */

/* For gmtime_r(). */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <time.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/clock.h>

#include <app/wall_clock.h>

LOG_MODULE_REGISTER(wall_clock, LOG_LEVEL_INF);

#define SYNCED BIT(0)

static K_EVENT_DEFINE(state);

int wall_clock_wait_synced(k_timeout_t timeout)
{
	return (k_event_wait(&state, SYNCED, false, timeout) != 0) ? 0 : -EAGAIN;
}

int64_t wall_clock_now_ms(void)
{
	struct timespec now;

	sys_clock_gettime(SYS_CLOCK_REALTIME, &now);
	return (int64_t)now.tv_sec * MSEC_PER_SEC + now.tv_nsec / NSEC_PER_MSEC;
}

/* Ask the time source once and set the clock from its answer. */
static int sync_once(void)
{
	struct timespec now;
	struct tm utc;
	int rc;

	rc = wall_clock_source_query(&now);
	if (rc == 0) {
		rc = sys_clock_settime(SYS_CLOCK_REALTIME, &now);
	}
	if (rc != 0) {
		return rc;
	}

	gmtime_r(&now.tv_sec, &utc);
	LOG_INF("wall clock set to %04d-%02d-%02d %02d:%02d:%02d UTC", utc.tm_year + 1900,
		utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec);
	k_event_post(&state, SYNCED);
	return 0;
}

static void wall_clock_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		int rc = sync_once();

		if (rc == 0) {
			k_sleep(K_SECONDS(CONFIG_APP_WALL_CLOCK_RESYNC_S));
		} else {
			LOG_WRN("no time from the time source (%d): retrying in %d s", rc,
				CONFIG_APP_WALL_CLOCK_RETRY_S);
			k_sleep(K_SECONDS(CONFIG_APP_WALL_CLOCK_RETRY_S));
		}
	}
}

K_THREAD_DEFINE(wall_clock_thread, CONFIG_APP_WALL_CLOCK_STACK_SIZE, wall_clock_task, NULL, NULL,
		NULL, CONFIG_APP_WALL_CLOCK_PRIORITY, 0, 0);
