/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/storage/flash_map.h>
#include <zephyr/ztest.h>

#include <app/reading_buffer.h>

/* A Reading whose Top temperature tells Readings apart. */
static struct reading reading_with_top(int16_t centi_celsius)
{
	struct reading r = {0};

	r.temperatures[MEASURING_POINT_TOP] = (struct measuring_point_temperature){
		.centi_celsius = centi_celsius, .valid = true};
	return r;
}

static void append(int16_t top, struct stored_reading *stored)
{
	struct reading r = reading_with_top(top);

	zassert_ok(reading_buffer_append(&r, stored));
}

/* Empty the Reading Buffer's flash, as a fresh device has it; settings stay. */
static void erase_reading_buffer(void)
{
	const struct flash_area *fa;

	zassert_ok(flash_area_open(PARTITION_ID(reading_buffer_partition), &fa));
	zassert_ok(flash_area_erase(fa, 0, fa->fa_size));
	flash_area_close(fa);
}

static void start_empty(void *fixture)
{
	ARG_UNUSED(fixture);
	erase_reading_buffer();
	zassert_ok(reading_buffer_init());
}

ZTEST_SUITE(reading_buffer, NULL, NULL, start_empty, NULL, NULL);

ZTEST(reading_buffer, test_a_stored_reading_is_the_oldest_undelivered)
{
	struct stored_reading stored, oldest;
	struct reading r = {0};

	r.temperatures[MEASURING_POINT_TOP] = (struct measuring_point_temperature){
		.centi_celsius = 7000, .valid = true};
	r.temperatures[MEASURING_POINT_MIDDLE] = (struct measuring_point_temperature){
		.centi_celsius = 5500, .valid = true};

	zassert_ok(reading_buffer_append(&r, &stored));
	zassert_equal(stored.sequence, 1);

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	zassert_equal(oldest.boot_epoch, stored.boot_epoch);
	zassert_equal(oldest.sequence, 1);
	zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius, 7000);
	zassert_true(oldest.reading.temperatures[MEASURING_POINT_TOP].valid);
	zassert_equal(oldest.reading.temperatures[MEASURING_POINT_MIDDLE].centi_celsius, 5500);
	zassert_false(oldest.reading.temperatures[MEASURING_POINT_BOTTOM].valid,
		      "bottom is missing");
}

/* 2026-12-15 08:05:00 UTC, a 5-minute mark. */
#define SOME_TIMESTAMP 1797321900LL

ZTEST(reading_buffer, test_a_stored_reading_keeps_its_timestamp_across_a_restart)
{
	struct stored_reading stored, oldest;
	struct reading r = reading_with_top(6000);

	r.timestamp = SOME_TIMESTAMP;
	zassert_ok(reading_buffer_append(&r, &stored));
	zassert_equal(stored.reading.timestamp, SOME_TIMESTAMP);

	zassert_ok(reading_buffer_init(), "restart");

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	zassert_equal(oldest.reading.timestamp, SOME_TIMESTAMP, "timestamp %lld",
		      (long long)oldest.reading.timestamp);
}

ZTEST(reading_buffer, test_readings_come_out_oldest_first_until_all_are_delivered)
{
	struct stored_reading oldest;

	append(6000, NULL);
	append(6100, NULL);
	append(6200, NULL);

	for (int i = 0; i < 3; i++) {
		zassert_ok(reading_buffer_oldest_undelivered(&oldest));
		zassert_equal(oldest.sequence, i + 1);
		zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius,
			      6000 + 100 * i);
		zassert_ok(reading_buffer_mark_delivered(&oldest));
	}

	zassert_equal(reading_buffer_oldest_undelivered(&oldest), -ENOENT,
		      "everything is Delivered");
}

ZTEST(reading_buffer, test_after_a_restart_the_sequence_goes_on_and_delivered_stays_delivered)
{
	struct stored_reading first, third, oldest, fourth;

	append(6000, &first);
	append(6100, NULL);
	append(6200, &third);
	zassert_ok(reading_buffer_mark_delivered(&first));

	zassert_ok(reading_buffer_init(), "restart");

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	zassert_equal(oldest.boot_epoch, first.boot_epoch);
	zassert_equal(oldest.sequence, 2);
	zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius, 6100);

	append(6300, &fourth);
	zassert_equal(fourth.boot_epoch, third.boot_epoch, "same boot epoch after a restart");
	zassert_equal(fourth.sequence, 4);
}

ZTEST(reading_buffer, test_an_empty_reading_buffer_at_init_starts_a_new_boot_epoch)
{
	struct stored_reading before, after;

	append(6000, NULL);
	append(6100, &before);

	erase_reading_buffer();
	zassert_ok(reading_buffer_init(), "restart with an empty Reading Buffer");

	append(6200, &after);
	zassert_equal(after.boot_epoch, before.boot_epoch + 1);
	zassert_equal(after.sequence, 1, "the sequence restarts");

	zassert_ok(reading_buffer_init(), "restart again, now with a Reading stored");
	append(6300, &after);
	zassert_equal(after.boot_epoch, before.boot_epoch + 1, "no new boot epoch");
	zassert_equal(after.sequence, 2);
}

/* Far more than the test's four-sector Reading Buffer holds. */
#define MORE_THAN_FIT 2000

ZTEST(reading_buffer, test_a_full_reading_buffer_overwrites_the_oldest_readings)
{
	struct stored_reading oldest;
	uint32_t expected;

	for (int i = 1; i <= MORE_THAN_FIT; i++) {
		append(i, NULL);
	}

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	zassert_true(oldest.sequence > 1, "the oldest Readings are gone");

	/* What is left runs without gaps up to the newest Reading. */
	expected = oldest.sequence;
	while (reading_buffer_oldest_undelivered(&oldest) == 0) {
		zassert_equal(oldest.sequence, expected);
		zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius,
			      (int16_t)expected);
		zassert_ok(reading_buffer_mark_delivered(&oldest));
		expected++;
	}
	zassert_equal(expected, MORE_THAN_FIT + 1, "the newest Reading was the last one");
}

/*
 * Readings Delivered before the wrap-around. Few enough that they, and the
 * next Reading, sit in the first sector (one holds about 170), so that the
 * search stops in the sector the wrap-around overwrites first.
 */
#define DELIVERED_BEFORE_WRAP 50
#define FIRST_UNDELIVERED     (DELIVERED_BEFORE_WRAP + 1)

ZTEST(reading_buffer, test_after_delivering_and_wrapping_around_the_oldest_undelivered_is_right)
{
	struct stored_reading oldest;
	uint32_t expected;

	/* Deliver the first Readings, so the search has moved past them. */
	for (int i = 1; i <= DELIVERED_BEFORE_WRAP; i++) {
		append(i, NULL);
	}
	while (reading_buffer_oldest_undelivered(&oldest) == 0) {
		zassert_ok(reading_buffer_mark_delivered(&oldest));
	}

	/* Store far more than fits, so the first sector is overwritten. */
	for (int i = FIRST_UNDELIVERED; i <= MORE_THAN_FIT; i++) {
		append(i, NULL);
	}

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	expected = oldest.sequence;
	zassert_true(expected > FIRST_UNDELIVERED, "the first sector is overwritten");
	while (reading_buffer_oldest_undelivered(&oldest) == 0) {
		zassert_equal(oldest.sequence, expected);
		zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius,
			      (int16_t)expected);
		zassert_ok(reading_buffer_mark_delivered(&oldest));
		expected++;
	}
	zassert_equal(expected, MORE_THAN_FIT + 1, "the newest Reading was the last one");
}

ZTEST(reading_buffer, test_after_a_restart_on_a_full_reading_buffer_the_sequence_goes_on)
{
	struct stored_reading oldest_before, oldest_after, next;

	for (int i = 1; i <= MORE_THAN_FIT; i++) {
		append(i, NULL);
	}
	zassert_ok(reading_buffer_oldest_undelivered(&oldest_before));

	zassert_ok(reading_buffer_init(), "restart");

	zassert_ok(reading_buffer_oldest_undelivered(&oldest_after));
	zassert_equal(oldest_after.sequence, oldest_before.sequence);
	append(0, &next);
	zassert_equal(next.boot_epoch, oldest_before.boot_epoch);
	zassert_equal(next.sequence, MORE_THAN_FIT + 1);
}

ZTEST(reading_buffer, test_readings_of_a_new_boot_epoch_are_not_delivered_yet)
{
	struct stored_reading delivered, fresh, oldest;

	append(6000, &delivered);
	zassert_ok(reading_buffer_mark_delivered(&delivered));

	erase_reading_buffer();
	zassert_ok(reading_buffer_init(), "restart with an empty Reading Buffer");
	append(6100, &fresh);
	zassert_equal(fresh.sequence, delivered.sequence, "same sequence number, new boot epoch");

	zassert_ok(reading_buffer_oldest_undelivered(&oldest));
	zassert_equal(oldest.boot_epoch, fresh.boot_epoch);
	zassert_equal(oldest.reading.temperatures[MEASURING_POINT_TOP].centi_celsius, 6100);
}

/* Bytes that are neither erased flash nor a Reading Buffer sector header. */
static void scribble_on_first_sector(void)
{
	static const uint8_t junk[16] = {0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0,
					 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0};
	const struct flash_area *fa;

	zassert_ok(flash_area_open(PARTITION_ID(reading_buffer_partition), &fa));
	zassert_ok(flash_area_write(fa, 0, junk, sizeof(junk)));
	flash_area_close(fa);
}

ZTEST(reading_buffer, test_a_reading_buffer_with_foreign_data_is_wiped_and_used)
{
	struct stored_reading before, after, oldest;

	append(6000, &before);

	erase_reading_buffer();
	scribble_on_first_sector();
	zassert_ok(reading_buffer_init(), "starts despite the foreign data");

	zassert_equal(reading_buffer_oldest_undelivered(&oldest), -ENOENT, "nothing stored");
	append(6100, &after);
	zassert_equal(after.boot_epoch, before.boot_epoch + 1, "the sequence restarts");
	zassert_equal(after.sequence, 1);
}
