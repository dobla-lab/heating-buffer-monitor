/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading.h>
#include <app/reading_buffer.h>

ZBUS_MSG_SUBSCRIBER_DEFINE(stored_listener);
ZBUS_CHAN_ADD_OBS(reading_stored, stored_listener, 0);

static struct reading reading_with_top(int16_t centi_celsius)
{
	struct reading r = {0};

	r.temperatures[MEASURING_POINT_TOP] = (struct measuring_point_temperature){
		.centi_celsius = centi_celsius, .valid = true};
	return r;
}

/* Publish a Reading, as the sensor task does, and wait for it to be stored. */
static struct stored_reading publish_and_wait(int16_t top)
{
	struct reading r = reading_with_top(top);
	const struct zbus_channel *chan;
	struct stored_reading stored;

	zassert_ok(zbus_chan_pub(&reading, &r, K_SECONDS(1)));
	zassert_ok(zbus_sub_wait_msg(&stored_listener, &chan, &stored, K_SECONDS(1)),
		   "no reading_stored within a second");
	zassert_equal_ptr(chan, &reading_stored);
	return stored;
}

/* Deliver whatever earlier launches left in the Reading Buffer. */
static void deliver_everything(void *fixture)
{
	struct stored_reading oldest;

	ARG_UNUSED(fixture);
	while (reading_buffer_oldest_undelivered(&oldest) == 0) {
		zassert_ok(reading_buffer_mark_delivered(&oldest));
	}
}

ZTEST_SUITE(storage_task, NULL, NULL, deliver_everything, NULL, NULL);

ZTEST(storage_task, test_a_published_reading_is_stored_then_announced)
{
	struct stored_reading stored = publish_and_wait(6500);
	struct stored_reading oldest;

	zassert_equal(stored.reading.temperatures[MEASURING_POINT_TOP].centi_celsius, 6500);

	zassert_ok(reading_buffer_oldest_undelivered(&oldest), "it is in the Reading Buffer");
	zassert_equal(oldest.boot_epoch, stored.boot_epoch);
	zassert_equal(oldest.sequence, stored.sequence);
	zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius, 6500);
}

ZTEST(storage_task, test_consecutive_readings_get_consecutive_sequence_numbers)
{
	struct stored_reading first = publish_and_wait(6000);
	struct stored_reading second = publish_and_wait(6100);

	zassert_equal(second.boot_epoch, first.boot_epoch);
	zassert_equal(second.sequence, first.sequence + 1);
}
