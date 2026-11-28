# 05 — MQTT sender (store-then-send)

Status: ready
Blocked by: 03, 04

## What
- Connect to Broker (plain MQTT, username/password) via NSOS on native_sim, Wi-Fi on hardware.
- On `reading_stored` and on (re)connect: send oldest non-Delivered entry, QoS 1, mark Delivered on PUBACK, advance cursor; paced backlog drain.
- Topic `heating/<device-id>/reading`, device id `heating_buffer_<mac>` (native_sim: fixed/derived fake MAC).
- Reconnect with backoff.

## Done when
- With Mosquitto: Readings arrive; stopping Mosquitto for a while, then restarting, delivers the backlog oldest-first without gaps.

## Comments
