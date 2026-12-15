/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * The MQTT message of a stored Reading. Temperatures go out in °C with two
 * decimals, written from the stored centi-°C without floating point; a
 * missing temperature is null.
 */

/* For gmtime_r(). */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdlib.h>
#include <time.h>

#include <zephyr/sys/printk.h>

#include <app/reading_message.h>

void reading_message_device_id(const uint8_t mac[READING_MESSAGE_MAC_SIZE],
			       char id[READING_MESSAGE_DEVICE_ID_SIZE])
{
	snprintk(id, READING_MESSAGE_DEVICE_ID_SIZE, "heating_buffer_%02x%02x%02x%02x%02x%02x",
		 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

void reading_message_topic(const char *device_id, char topic[READING_MESSAGE_TOPIC_SIZE])
{
	snprintk(topic, READING_MESSAGE_TOPIC_SIZE, "heating/%s/reading", device_id);
}

/* Append to buf at *len, as snprintk does; false once it no longer fits. */
static bool append(char *buf, size_t size, size_t *len, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintk(buf + *len, size - *len, fmt, ap);
	va_end(ap);

	if (n < 0 || (size_t)n >= size - *len) {
		return false;
	}
	*len += n;
	return true;
}

static bool append_temperature(char *buf, size_t size, size_t *len, const char *name,
			       const struct measuring_point_temperature *t)
{
	int magnitude;

	if (!t->valid) {
		return append(buf, size, len, ",\"%s\":null", name);
	}
	magnitude = abs(t->centi_celsius);
	return append(buf, size, len, ",\"%s\":%s%d.%02d", name, (t->centi_celsius < 0) ? "-" : "",
		      magnitude / 100, magnitude % 100);
}

int reading_message_payload(const char *device_id, const struct stored_reading *stored, char *buf,
			    size_t size)
{
	time_t timestamp = (time_t)stored->reading.timestamp;
	size_t len = 0;
	struct tm utc;
	bool ok;

	gmtime_r(&timestamp, &utc);

	ok = append(buf, size, &len,
		    "{\"device_id\":\"%s\",\"boot_epoch\":%u,\"sequence\":%u,"
		    "\"timestamp\":\"%04d-%02d-%02dT%02d:%02d:%02dZ\"",
		    device_id, stored->boot_epoch, stored->sequence, utc.tm_year + 1900, utc.tm_mon + 1,
		    utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec);
	for (int i = 0; ok && i < MEASURING_POINT_COUNT; i++) {
		ok = append_temperature(buf, size, &len, measuring_point_name(i),
					&stored->reading.temperatures[i]);
	}
	ok = ok && append(buf, size, &len, "}");

	return ok ? (int)len : -ENOMEM;
}
