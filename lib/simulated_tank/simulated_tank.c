/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>

#include <app/simulated_tank.h>

#define INITIAL_CENTI_CELSIUS                                                                      \
	{                                                                                          \
		[MEASURING_POINT_TOP] = 7000,                                                      \
		[MEASURING_POINT_MIDDLE] = 5500,                                                   \
		[MEASURING_POINT_BOTTOM] = 4000,                                                   \
	}

static const int16_t initial_centi_celsius[MEASURING_POINT_COUNT] = INITIAL_CENTI_CELSIUS;

static K_MUTEX_DEFINE(lock);
static int16_t centi_celsius[MEASURING_POINT_COUNT] = INITIAL_CENTI_CELSIUS;
static bool failed[MEASURING_POINT_COUNT];

/* Tank time: uptime x CONFIG_SIMULATED_TANK_TIME_SCALE, caught up on demand. */
static int64_t tank_time_ms;

static bool is_valid(enum measuring_point_position position)
{
	return (unsigned int)position < MEASURING_POINT_COUNT;
}

void simulated_tank_reset(void)
{
	k_mutex_lock(&lock, K_FOREVER);
	memcpy(centi_celsius, initial_centi_celsius, sizeof(centi_celsius));
	memset(failed, 0, sizeof(failed));
	k_mutex_unlock(&lock);
}

/* Bring the tank up to the current tank time. Caller holds the lock. */
static void catch_up(void)
{
	int64_t now_ms = k_uptime_get() * CONFIG_SIMULATED_TANK_TIME_SCALE;

	/* The temperatures stay constant for now; #10 evolves them over the elapsed time. */
	tank_time_ms = now_ms;
}

int simulated_tank_temperature(enum measuring_point_position position, int16_t *value)
{
	int rc = 0;

	if (!is_valid(position)) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	catch_up();
	if (failed[position]) {
		rc = -EIO;
	} else {
		*value = centi_celsius[position];
	}
	k_mutex_unlock(&lock);

	return rc;
}

int simulated_tank_set(enum measuring_point_position position, int16_t value)
{
	if (!is_valid(position)) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	catch_up();
	centi_celsius[position] = value;
	k_mutex_unlock(&lock);

	return 0;
}

int simulated_tank_fail(enum measuring_point_position position, bool is_failed)
{
	if (!is_valid(position)) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	catch_up();
	failed[position] = is_failed;
	k_mutex_unlock(&lock);

	return 0;
}
