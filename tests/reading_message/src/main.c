/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/ztest.h>

#include <app/reading_message.h>

#define DEVICE_ID "heating_buffer_a1b2c3d4e5f6"

/* 2026-12-15 08:05:00 UTC, a 5-minute mark. */
#define SOME_TIMESTAMP 1797321900LL

static struct stored_reading stored(int16_t top, int16_t middle, int16_t bottom)
{
	struct stored_reading s = {
		.boot_epoch = 3,
		.sequence = 42,
		.reading.timestamp = SOME_TIMESTAMP,
	};
	const int16_t centi[MEASURING_POINT_COUNT] = {top, middle, bottom};

	for (int i = 0; i < MEASURING_POINT_COUNT; i++) {
		s.reading.temperatures[i] = (struct measuring_point_temperature){
			.centi_celsius = centi[i], .valid = true};
	}
	return s;
}

static void assert_payload(const struct stored_reading *s, const char *expected)
{
	char buf[READING_MESSAGE_PAYLOAD_SIZE];
	int len = reading_message_payload(DEVICE_ID, s, buf, sizeof(buf));

	zassert_equal(len, (int)strlen(expected), "length %d", len);
	zassert_str_equal(buf, expected);
}

ZTEST_SUITE(reading_message, NULL, NULL, NULL, NULL, NULL);

ZTEST(reading_message, test_a_reading_goes_out_as_json_in_degrees_celsius)
{
	struct stored_reading s = stored(6512, 4800, 3005);

	assert_payload(&s, "{\"device_id\":\"heating_buffer_a1b2c3d4e5f6\",\"boot_epoch\":3,"
			   "\"sequence\":42,\"timestamp\":\"2026-12-15T08:05:00Z\","
			   "\"top\":65.12,\"middle\":48.00,\"bottom\":30.05}");
}

ZTEST(reading_message, test_a_failed_measuring_point_is_null)
{
	struct stored_reading s = stored(6512, 4800, 3005);

	s.reading.temperatures[MEASURING_POINT_MIDDLE].valid = false;

	assert_payload(&s, "{\"device_id\":\"heating_buffer_a1b2c3d4e5f6\",\"boot_epoch\":3,"
			   "\"sequence\":42,\"timestamp\":\"2026-12-15T08:05:00Z\","
			   "\"top\":65.12,\"middle\":null,\"bottom\":30.05}");
}

ZTEST(reading_message, test_temperatures_below_zero_keep_their_sign)
{
	struct stored_reading s = stored(-5, -100, -1234);

	assert_payload(&s, "{\"device_id\":\"heating_buffer_a1b2c3d4e5f6\",\"boot_epoch\":3,"
			   "\"sequence\":42,\"timestamp\":\"2026-12-15T08:05:00Z\","
			   "\"top\":-0.05,\"middle\":-1.00,\"bottom\":-12.34}");
}

ZTEST(reading_message, test_a_payload_that_does_not_fit_is_refused)
{
	struct stored_reading s = stored(6512, 4800, 3005);
	char buf[40];

	zassert_equal(reading_message_payload(DEVICE_ID, &s, buf, sizeof(buf)), -ENOMEM);
}

ZTEST(reading_message, test_the_device_id_is_the_mac_in_lowercase_hex)
{
	const uint8_t mac[READING_MESSAGE_MAC_SIZE] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0x06};
	char id[READING_MESSAGE_DEVICE_ID_SIZE];

	reading_message_device_id(mac, id);
	zassert_str_equal(id, "heating_buffer_a1b2c3d4e506");
}

ZTEST(reading_message, test_readings_go_to_a_topic_under_the_device_id)
{
	char topic[READING_MESSAGE_TOPIC_SIZE];

	reading_message_topic(DEVICE_ID, topic);
	zassert_str_equal(topic, "heating/heating_buffer_a1b2c3d4e5f6/reading");
}

ZTEST(reading_message, test_the_longest_payload_fits)
{
	struct stored_reading s = stored(INT16_MIN, INT16_MIN, INT16_MIN);

	s.boot_epoch = UINT32_MAX;
	s.sequence = UINT32_MAX;
	s.reading.timestamp = 253402300799LL; /* 9999-12-31 23:59:59 UTC */

	assert_payload(&s, "{\"device_id\":\"heating_buffer_a1b2c3d4e5f6\",\"boot_epoch\":4294967295,"
			   "\"sequence\":4294967295,\"timestamp\":\"9999-12-31T23:59:59Z\","
			   "\"top\":-327.68,\"middle\":-327.68,\"bottom\":-327.68}");
}
