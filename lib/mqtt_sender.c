/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * MQTT sender: keeps a connection to the Broker and delivers the Reading
 * Buffer through it, oldest Reading first (ADR-0002). Each Reading goes out
 * with QoS 1 and is marked Delivered only once the Broker's PUBACK for it
 * has arrived; then the next one follows, paced, until none is left. A
 * drain starts at every (re)connect and whenever the storage task announces
 * a new Reading on `reading_stored`, so fresh Readings queue behind the
 * backlog. A failed or lost connection is retried with exponential backoff;
 * the wait starts over only once a connection has lasted. A keep-alive ping
 * the Broker does not answer counts as a lost connection.
 *
 * Everything runs on this one thread: the MQTT client is driven by polling
 * its socket, never from two threads at once.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/drivers/hwinfo.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/mqtt.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include <app/reading_buffer.h>
#include <app/reading_message.h>

LOG_MODULE_REGISTER(mqtt_sender, LOG_LEVEL_INF);

/* Longest poll while idle, so a new Reading is picked up within it. */
#define IDLE_POLL_MS 1000

#define RESPONSE_TIMEOUT_MS (CONFIG_APP_MQTT_SENDER_RESPONSE_TIMEOUT_S * MSEC_PER_SEC)

BUILD_ASSERT(CONFIG_APP_MQTT_SENDER_BACKOFF_MAX_S >= CONFIG_APP_MQTT_SENDER_BACKOFF_MIN_S,
	     "the longest backoff must not be shorter than the first");

static char device_id[READING_MESSAGE_DEVICE_ID_SIZE];
static char topic[READING_MESSAGE_TOPIC_SIZE];

static struct mqtt_client client;
static struct sockaddr_storage broker;
static uint8_t rx_buffer[256];
static uint8_t tx_buffer[256 + READING_MESSAGE_PAYLOAD_SIZE];
static struct mqtt_utf8 username;
static struct mqtt_utf8 password;

static bool connected;
static uint16_t awaited_message_id;
static bool acked;

/* Set by the storage task's announcement, cleared when a drain starts. */
static atomic_t reading_announced;

/*
 * A Reading was confirmed by the Broker but could not be marked Delivered:
 * the next idle round tries again (and sends it again: at-least-once).
 */
static bool delivery_unfinished;

static void on_reading_stored(const struct zbus_channel *chan)
{
	ARG_UNUSED(chan);
	atomic_set(&reading_announced, 1);
}

ZBUS_LISTENER_DEFINE(mqtt_sender_listener, on_reading_stored);
ZBUS_CHAN_ADD_OBS(reading_stored, mqtt_sender_listener, 0);

/*
 * The MAC the device id is built from: the chip's base MAC on hardware; in
 * the Simulation a fixed, locally administered one, so the device id stays
 * the same across launches.
 */
static void read_mac(uint8_t mac[READING_MESSAGE_MAC_SIZE])
{
	if (IS_ENABLED(CONFIG_BOARD_NATIVE_SIM)) {
		static const uint8_t sim_mac[READING_MESSAGE_MAC_SIZE] = {0x02, 0x00, 0x00,
									   0x00, 0x00, 0x01};

		memcpy(mac, sim_mac, sizeof(sim_mac));
		return;
	}

	memset(mac, 0, READING_MESSAGE_MAC_SIZE);
	if (hwinfo_get_device_id(mac, READING_MESSAGE_MAC_SIZE) != READING_MESSAGE_MAC_SIZE) {
		LOG_ERR("no MAC address: the device id is all zeros");
	}
}

static void on_mqtt_event(struct mqtt_client *c, const struct mqtt_evt *evt)
{
	ARG_UNUSED(c);

	switch (evt->type) {
	case MQTT_EVT_CONNACK:
		connected = (evt->result == 0);
		if (!connected) {
			LOG_WRN("Broker refused the connection (%d)", evt->result);
		}
		break;
	case MQTT_EVT_DISCONNECT:
		connected = false;
		break;
	case MQTT_EVT_PUBACK:
		if (evt->result == 0 && evt->param.puback.message_id == awaited_message_id) {
			acked = true;
		}
		break;
	default:
		break;
	}
}

static int resolve_broker(void)
{
	struct zsock_addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
	struct zsock_addrinfo *res;
	char port[6];
	int rc;

	snprintk(port, sizeof(port), "%d", CONFIG_APP_BROKER_PORT);
	rc = zsock_getaddrinfo(CONFIG_APP_BROKER_HOST, port, &hints, &res);
	if (rc != 0) {
		LOG_WRN("resolving %s failed (%d)", CONFIG_APP_BROKER_HOST, rc);
		return -EHOSTUNREACH;
	}
	memcpy(&broker, res->ai_addr, MIN(res->ai_addrlen, sizeof(broker)));
	zsock_freeaddrinfo(res);
	return 0;
}

static void init_client(void)
{
	mqtt_client_init(&client);
	client.broker = &broker;
	client.evt_cb = on_mqtt_event;
	client.client_id.utf8 = (const uint8_t *)device_id;
	client.client_id.size = strlen(device_id);
	client.protocol_version = MQTT_VERSION_3_1_1;
	client.transport.type = MQTT_TRANSPORT_NON_SECURE;
	client.rx_buf = rx_buffer;
	client.rx_buf_size = sizeof(rx_buffer);
	client.tx_buf = tx_buffer;
	client.tx_buf_size = sizeof(tx_buffer);

	if (strlen(CONFIG_APP_BROKER_USERNAME) > 0) {
		username = (struct mqtt_utf8)MQTT_UTF8_LITERAL(CONFIG_APP_BROKER_USERNAME);
		client.user_name = &username;
		password = (struct mqtt_utf8)MQTT_UTF8_LITERAL(CONFIG_APP_BROKER_PASSWORD);
		client.password = &password;
	}
}

/*
 * Wait up to timeout_ms for the Broker to send something and handle it, and
 * send a keep-alive ping when one is due. Negative if the connection failed,
 * also when the previous ping is still unanswered as the next one falls due.
 */
static int handle_input(int timeout_ms)
{
	struct zsock_pollfd fd = {.fd = client.transport.tcp.sock, .events = ZSOCK_POLLIN};
	int rc;

	timeout_ms = MIN(timeout_ms, mqtt_keepalive_time_left(&client));
	rc = zsock_poll(&fd, 1, timeout_ms);
	if (rc < 0) {
		return -errno;
	}
	if (rc > 0) {
		if (fd.revents & (ZSOCK_POLLERR | ZSOCK_POLLHUP | ZSOCK_POLLNVAL)) {
			return -ECONNRESET;
		}
		rc = mqtt_input(&client);
		if (rc != 0) {
			return rc;
		}
	}
	if (mqtt_keepalive_time_left(&client) == 0 && client.unacked_ping > 0) {
		return -ETIMEDOUT;
	}
	rc = mqtt_live(&client);
	return (rc == -EAGAIN) ? 0 : rc;
}

/* Handle input until done becomes true; -ETIMEDOUT after timeout_ms. */
static int wait_for(const bool *done, int timeout_ms)
{
	int64_t deadline = k_uptime_get() + timeout_ms;

	while (!*done) {
		int64_t left = deadline - k_uptime_get();
		int rc;

		if (left <= 0) {
			return -ETIMEDOUT;
		}
		rc = handle_input((int)left);
		if (rc != 0) {
			return rc;
		}
	}
	return 0;
}

static int connect_to_broker(void)
{
	int rc;

	rc = resolve_broker();
	if (rc != 0) {
		return rc;
	}

	connected = false;
	rc = mqtt_connect(&client);
	if (rc != 0) {
		return rc;
	}

	rc = wait_for(&connected, RESPONSE_TIMEOUT_MS);
	if (rc != 0) {
		mqtt_abort(&client);
	}
	return rc;
}

/*
 * Publish the oldest Reading that is not yet Delivered and mark it Delivered
 * once the Broker has confirmed it: 0, or -ENOENT if there is nothing to
 * deliver now. Anything else means the connection is no longer usable.
 */
static int deliver_oldest(void)
{
	static char payload[READING_MESSAGE_PAYLOAD_SIZE];
	static uint16_t last_message_id;
	struct mqtt_publish_param param = {0};
	struct stored_reading stored;
	int len;
	int rc;

	rc = reading_buffer_oldest_undelivered(&stored);
	if (rc != 0) {
		/* -ENODEV: the Reading Buffer is unavailable, so nothing ever is. */
		return -ENOENT;
	}

	/* Cannot fail: payload has READING_MESSAGE_PAYLOAD_SIZE bytes. */
	len = reading_message_payload(device_id, &stored, payload, sizeof(payload));

	/* Message id 0 is not allowed for QoS 1. */
	last_message_id = (last_message_id == UINT16_MAX) ? 1 : last_message_id + 1;

	param.message.topic.topic.utf8 = (const uint8_t *)topic;
	param.message.topic.topic.size = strlen(topic);
	param.message.topic.qos = MQTT_QOS_1_AT_LEAST_ONCE;
	param.message.payload.data = (uint8_t *)payload;
	param.message.payload.len = len;
	param.message_id = last_message_id;

	awaited_message_id = last_message_id;
	acked = false;
	rc = mqtt_publish(&client, &param);
	if (rc == 0) {
		rc = wait_for(&acked, RESPONSE_TIMEOUT_MS);
	}
	if (rc != 0) {
		LOG_WRN("delivering Reading %u failed (%d)", stored.sequence, rc);
		return rc;
	}

	rc = reading_buffer_mark_delivered(&stored);
	if (rc != 0) {
		/* Stay connected and try again in the next idle round. */
		delivery_unfinished = true;
		return -ENOENT;
	}
	LOG_INF("Delivered Reading %u (boot epoch %u)", stored.sequence, stored.boot_epoch);
	return 0;
}

/* Deliver the Reading Buffer for as long as the connection lasts. */
static void deliver_while_connected(void)
{
	bool draining = true;

	while (true) {
		int rc;

		if (draining) {
			rc = deliver_oldest();
			if (rc == -ENOENT) {
				draining = false;
				continue;
			}
			if (rc != 0) {
				return;
			}
			rc = handle_input(CONFIG_APP_MQTT_SENDER_DRAIN_PACE_MS);
		} else {
			rc = handle_input(IDLE_POLL_MS);
			if (atomic_cas(&reading_announced, 1, 0) || delivery_unfinished) {
				delivery_unfinished = false;
				draining = true;
			}
		}
		if (rc == 0 && !connected) {
			rc = -ENOTCONN;
		}
		if (rc != 0) {
			LOG_WRN("connection to the Broker lost (%d)", rc);
			return;
		}
	}
}

static void mqtt_sender_task(void *p1, void *p2, void *p3)
{
	int backoff_s = CONFIG_APP_MQTT_SENDER_BACKOFF_MIN_S;
	uint8_t mac[READING_MESSAGE_MAC_SIZE];

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	read_mac(mac);
	reading_message_device_id(mac, device_id);
	reading_message_topic(device_id, topic);
	LOG_INF("device id %s", device_id);

	init_client();

	while (true) {
		int rc = connect_to_broker();

		if (rc == 0) {
			int64_t connected_at = k_uptime_get();

			LOG_INF("connected to the Broker at %s:%d", CONFIG_APP_BROKER_HOST,
				CONFIG_APP_BROKER_PORT);
			atomic_clear(&reading_announced);
			delivery_unfinished = false;
			deliver_while_connected();
			mqtt_abort(&client);

			/*
			 * A connection that lasted resets the backoff; one that
			 * drops at once (e.g. another client with the same id)
			 * backs off like a failed attempt.
			 */
			if (k_uptime_get() - connected_at >=
			    CONFIG_APP_MQTT_SENDER_BACKOFF_MAX_S * MSEC_PER_SEC) {
				backoff_s = CONFIG_APP_MQTT_SENDER_BACKOFF_MIN_S;
			}
			LOG_WRN("reconnecting in %d s", backoff_s);
		} else {
			LOG_WRN("no connection to the Broker at %s:%d (%d): retrying in %d s",
				CONFIG_APP_BROKER_HOST, CONFIG_APP_BROKER_PORT, rc, backoff_s);
		}

		k_sleep(K_SECONDS(backoff_s));
		backoff_s = MIN(2 * backoff_s, CONFIG_APP_MQTT_SENDER_BACKOFF_MAX_S);
	}
}

K_THREAD_DEFINE(mqtt_sender_thread, CONFIG_APP_MQTT_SENDER_STACK_SIZE, mqtt_sender_task, NULL,
		NULL, NULL, CONFIG_APP_MQTT_SENDER_PRIORITY, 0, 0);
