/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

BUILD_ASSERT(PARTITION_EXISTS(reading_buffer_partition),
	     "board overlay must define the reading_buffer_partition");

/*
 * Everything else runs in its own thread: the wall clock (lib/wall_clock.c)
 * gets UTC over SNTP, the sensor task (lib/sensor_task.c) then takes a Reading
 * at every CONFIG_APP_READING_INTERVAL_S mark, the storage task
 * (lib/storage_task.c) stores it in the Reading Buffer, and the MQTT sender
 * (lib/mqtt_sender.c) delivers it to the Broker.
 */
int main(void)
{
	LOG_INF("Buffer Tank Monitor booted on %s", CONFIG_BOARD_TARGET);
	LOG_INF("Reading Buffer partition: offset 0x%06x, %u KiB",
		(unsigned int)PARTITION_OFFSET(reading_buffer_partition),
		(unsigned int)(PARTITION_SIZE(reading_buffer_partition) / 1024));

	if (!IS_ENABLED(CONFIG_APP_SENSOR_TASK)) {
		LOG_WRN("no heating,measuring-point nodes in devicetree: no Readings");
	}

	return 0;
}
