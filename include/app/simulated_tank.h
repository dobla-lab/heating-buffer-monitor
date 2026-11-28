/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_SIMULATED_TANK_H_
#define APP_SIMULATED_TANK_H_

#include <stdbool.h>
#include <stdint.h>

#include <app/measuring_point.h>

/*
 * The Simulated Tank: a stand-in for the Buffer Tank that exists only in the
 * Simulation. Plain C, not a Zephyr device; the heating,sim-temperature driver
 * asks it for the temperature at its Measuring Point.
 *
 * Temperatures are in hundredths of a degree Celsius.
 */

/* Temperature at a Measuring Point; -EIO for a Failed Measuring Point. */
int simulated_tank_temperature(enum measuring_point_position position, int16_t *value);

/* Set a Measuring Point's temperature once. */
int simulated_tank_set(enum measuring_point_position position, int16_t value);

/* Keep a Measuring Point failed until called again with is_failed = false. */
int simulated_tank_fail(enum measuring_point_position position, bool is_failed);

/* Back to the state at the start of the Simulation. */
void simulated_tank_reset(void);

#endif /* APP_SIMULATED_TANK_H_ */
