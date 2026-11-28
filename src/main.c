/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

BUILD_ASSERT(PARTITION_EXISTS(reading_buffer_partition),
	     "board overlay must define the reading_buffer_partition");

int main(void)
{
	LOG_INF("Buffer Tank Monitor booted on %s", CONFIG_BOARD_TARGET);
	LOG_INF("Reading Buffer partition: offset 0x%06x, %u KiB",
		(unsigned int)PARTITION_OFFSET(reading_buffer_partition),
		(unsigned int)(PARTITION_SIZE(reading_buffer_partition) / 1024));

	while (true) {
		k_sleep(K_SECONDS(10));
		LOG_INF("alive, uptime %lld s", k_uptime_get() / MSEC_PER_SEC);
	}

	return 0;
}
