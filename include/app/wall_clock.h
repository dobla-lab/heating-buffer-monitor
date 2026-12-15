/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_WALL_CLOCK_H_
#define APP_WALL_CLOCK_H_

#include <stdint.h>
#include <time.h>

#include <zephyr/kernel.h>

/*
 * The wall clock: UTC from a time source (SNTP), asked at boot until it
 * answers, then again every CONFIG_APP_WALL_CLOCK_RESYNC_S seconds. The board
 * has no RTC, so until the first answer since boot there is no wall-clock
 * time.
 */

/* Wait until the wall clock has been set since boot: 0, or -EAGAIN on timeout. */
int wall_clock_wait_synced(k_timeout_t timeout);

/* UTC in milliseconds since the Unix epoch; meaningful only once synced. */
int64_t wall_clock_now_ms(void);

/*
 * The time source: write the current UTC time to now and return 0, or return
 * a negative errno. CONFIG_APP_WALL_CLOCK_SNTP provides one; without it the
 * application (or a test) must.
 */
int wall_clock_source_query(struct timespec *now);

#endif /* APP_WALL_CLOCK_H_ */
