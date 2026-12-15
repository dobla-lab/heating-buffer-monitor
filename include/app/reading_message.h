/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_READING_MESSAGE_H_
#define APP_READING_MESSAGE_H_

#include <stddef.h>
#include <stdint.h>

#include <app/reading_buffer.h>

/*
 * The MQTT message that delivers a stored Reading to the Broker: its device
 * id, its topic and its JSON payload (spec, MQTT contract).
 */

/* A MAC address, in bytes. */
#define READING_MESSAGE_MAC_SIZE 6

/* "heating_buffer_" and the MAC as 12 lowercase hex digits, with its NUL. */
#define READING_MESSAGE_DEVICE_ID_SIZE (sizeof("heating_buffer_") + 12)

/* "heating/<device-id>/reading", with its NUL. */
#define READING_MESSAGE_TOPIC_SIZE                                                                 \
	(sizeof("heating/") - 1 + READING_MESSAGE_DEVICE_ID_SIZE - 1 + sizeof("/reading"))

/*
 * The longest payload, with its NUL: largest boot epoch and sequence number,
 * the last second of a four-digit year, every temperature at its most
 * negative.
 */
#define READING_MESSAGE_PAYLOAD_SIZE                                                               \
	sizeof("{\"device_id\":\"heating_buffer_000000000000\",\"boot_epoch\":4294967295,"            \
	       "\"sequence\":4294967295,\"timestamp\":\"9999-12-31T23:59:59Z\","                    \
	       "\"top\":-327.68,\"middle\":-327.68,\"bottom\":-327.68}")

/* The device id for a MAC address. */
void reading_message_device_id(const uint8_t mac[READING_MESSAGE_MAC_SIZE],
			       char id[READING_MESSAGE_DEVICE_ID_SIZE]);

/* The topic a device's Readings are delivered on. */
void reading_message_topic(const char *device_id, char topic[READING_MESSAGE_TOPIC_SIZE]);

/*
 * The JSON payload of a stored Reading: its length, or -ENOMEM if it does not
 * fit in size bytes with its NUL. READING_MESSAGE_PAYLOAD_SIZE bytes always
 * fit, for timestamps up to the end of the year 9999.
 */
int reading_message_payload(const char *device_id, const struct stored_reading *stored, char *buf,
			    size_t size);

#endif /* APP_READING_MESSAGE_H_ */
