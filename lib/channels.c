/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The zbus channels between the tasks, defined in one place so that each task
 * builds without the others.
 */

#include <zephyr/zbus/zbus.h>

#include <app/reading.h>

ZBUS_CHAN_DEFINE(reading, struct reading, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));

#ifdef CONFIG_APP_STORAGE_TASK
#include <app/reading_buffer.h>

ZBUS_CHAN_DEFINE(reading_stored, struct stored_reading, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(0));
#endif
