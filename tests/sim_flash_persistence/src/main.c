/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>
#include <posix_board_if.h>

LOG_MODULE_REGISTER(flashcheck, LOG_LEVEL_INF);

static const uint8_t marker[8] = {'H', 'B', 'M', '-', 'P', 'E', 'R', 'S'};

int main(void)
{
	const struct flash_area *fa;
	uint8_t buf[sizeof(marker)];
	int rc;

	rc = flash_area_open(PARTITION_ID(reading_buffer_partition), &fa);
	if (rc) {
		LOG_ERR("flash_area_open: %d", rc);
		posix_exit(1);
	}

	rc = flash_area_read(fa, 0, buf, sizeof(buf));
	if (rc) {
		LOG_ERR("flash_area_read: %d", rc);
		posix_exit(1);
	}

	if (memcmp(buf, marker, sizeof(marker)) == 0) {
		LOG_INF("RESULT: PERSISTED - marker from the previous launch survived");
	} else {
		LOG_INF("RESULT: ERASED or no marker - first bytes %02x %02x %02x %02x",
			buf[0], buf[1], buf[2], buf[3]);
	}

	rc = flash_area_erase(fa, 0, 4096);
	if (rc == 0) {
		rc = flash_area_write(fa, 0, marker, sizeof(marker));
	}
	if (rc) {
		LOG_ERR("writing marker: %d", rc);
		posix_exit(1);
	}

	LOG_INF("marker written; launch again in the same directory");
	flash_area_close(fa);
	posix_exit(0);

	return 0;
}
