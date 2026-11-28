# Every Reading is stored on flash before it is sent

The sensor task publishes a **Reading** on zbus, the storage task appends it to the flash circular buffer (FCB) and then announces "reading stored"; the MQTT sender only ever sends the oldest not-yet-**Delivered** entry from flash and marks it **Delivered** after the **Broker**'s QoS 1 PUBACK. We rejected letting storage and sender both subscribe to the raw Reading in parallel, because that creates two diverging paths (live vs. backlog) and a window where a Reading is sent but not persisted, or persisted but never resent.

## Consequences

- Every Reading costs one flash write even when online; at one Reading per 5 minutes this is negligible for wear, but it would need revisiting for much higher rates.
- During backlog drain, fresh Readings queue behind older ones, so the **Webapp** must accept late, out-of-real-time arrivals ordered by timestamp.
- Delivery is at-least-once; the **Webapp** deduplicates on (device id, boot epoch, sequence number).
