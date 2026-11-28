/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Storage task: stores every Reading from the zbus channel `reading` in the
 * Reading Buffer, then publishes it on `reading_stored` with its boot epoch
 * and sequence number. A Reading goes to the Broker only once it is on
 * flash (ADR-0002).
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading.h>
#include <app/reading_buffer.h>

LOG_MODULE_REGISTER(storage_task, LOG_LEVEL_INF);

ZBUS_MSG_SUBSCRIBER_DEFINE(storage_task_sub);
ZBUS_CHAN_ADD_OBS(reading, storage_task_sub, 0);

static bool is_mounted;

/* Before any thread starts, so nothing uses the Reading Buffer unmounted. */
static int mount_reading_buffer(void)
{
	int rc = reading_buffer_init();

	is_mounted = (rc == 0);
	if (!is_mounted) {
		LOG_ERR("Reading Buffer unavailable (%d): Readings are not stored", rc);
	}
	return 0;
}

SYS_INIT(mount_reading_buffer, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static void storage_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		const struct zbus_channel *chan;
		struct stored_reading stored;
		struct reading r;
		int rc;

		if (zbus_sub_wait_msg(&storage_task_sub, &chan, &r, K_FOREVER) != 0 ||
		    !is_mounted) {
			continue;
		}

		rc = reading_buffer_append(&r, &stored);
		if (rc != 0) {
			continue;
		}
		LOG_INF("Stored Reading %u (boot epoch %u)", stored.sequence, stored.boot_epoch);

		rc = zbus_chan_pub(&reading_stored, &stored, K_SECONDS(1));
		if (rc != 0) {
			LOG_ERR("announcing Reading %u failed (%d)", stored.sequence, rc);
		}
	}
}

K_THREAD_DEFINE(storage_task_thread, CONFIG_APP_STORAGE_TASK_STACK_SIZE, storage_task, NULL, NULL,
		NULL, CONFIG_APP_STORAGE_TASK_PRIORITY, 0, 0);
