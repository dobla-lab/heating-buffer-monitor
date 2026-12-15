/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The wall clock's time source: one SNTP query to CONFIG_APP_WALL_CLOCK_SNTP_SERVER.
 */

#include <zephyr/net/sntp.h>
#include <zephyr/sys/time_units.h>

#include <app/wall_clock.h>

int wall_clock_source_query(struct timespec *now)
{
	struct sntp_time ts;
	int rc;

	rc = sntp_simple(CONFIG_APP_WALL_CLOCK_SNTP_SERVER, CONFIG_APP_WALL_CLOCK_SNTP_TIMEOUT_MS,
			 &ts);
	if (rc < 0) {
		return rc;
	}

	now->tv_sec = (time_t)ts.seconds;
	now->tv_nsec = (long)(((uint64_t)ts.fraction * NSEC_PER_SEC) >> 32);
	return 0;
}
