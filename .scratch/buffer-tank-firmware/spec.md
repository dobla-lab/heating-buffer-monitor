# Buffer Tank Firmware — Spec

Vocabulary: see `GLOSSARY.md`. Decisions: `docs/adr/0001`–`0003`.

## Goal

Zephyr firmware for an ESP32-S3 that takes a **Reading** of the **Buffer Tank** (**Top**, **Middle**, **Bottom**) every 5 minutes, stores it in the **Reading Buffer** on flash, and delivers it to the **Broker** over MQTT. The separate **Webapp** owns history, statistics and the **Firing Recommendation** (ADR-0001). Development starts in **Simulation** on `native_sim`; the ESP32-S3 build must always compile.

## Targets

| | Simulation | Hardware |
|---|---|---|
| Board | `native_sim/native/64` (in Linux dev container) | `esp32s3_devkitc/esp32s3/procpu` (DevKitC-1, N16R8) |
| Sensors | `heating,sim-temperature` driven by the **Tank Model** | 3× DS18B20, 3-wire, `zephyr,w1-gpio` on GPIO 4, 4.7 kΩ pull-up |
| Network | Native offloaded sockets, Mosquitto container | Wi-Fi, Mosquitto in home network |
| Reading interval | 10 s (Tank Model advances 5 min per Reading) | 300 s, aligned to wall-clock 5-minute marks |
| Flash | sim flash in `flash.bin`, kept across launches; `--flash_erase` empties it (ADR-0003) | 16 MB, layout below |

PSRAM stays disabled on hardware (Octal PSRAM occupies GPIO 35–37).

The Simulation uses the 64-bit `native_sim` variant: the 32-bit default needs x86 multilib, which the arm64 dev container (Apple Silicon host) does not have.

## Architecture (zbus)

1. **Sensor task** — at each interval (only after the first SNTP sync since boot) reads every `heating,measuring-point` node's sensor; publishes one `reading` message. A failed/unknown sensor yields a missing value, not a dropped Reading.
2. **Storage task** — subscribes to `reading`; appends to the FCB on the Reading Buffer partition; assigns boot epoch + sequence number; publishes `reading_stored`.
3. **MQTT sender** — subscribes to `reading_stored`; always sends the oldest not-**Delivered** entry from FCB, QoS 1; marks it **Delivered** on PUBACK and persists the delivery cursor; paces backlog drain; fresh Readings queue behind backlog (ADR-0002).
4. **Health** — hourly `status` message; `online`/`offline` via MQTT LWT.
5. **Time** — SNTP at boot (blocking first Reading) and daily resync. No RTC/battery.
6. **Watchdog** — hardware watchdog fed by sensor and sender tasks.

## Storage

- FCB on a dedicated partition; sector-rotating writes provide wear levelling.
- Sized for ≥ 30 days outage (~8 640 Readings); oldest overwritten when full.
- Persisted in settings partition: boot epoch, delivery cursor.
- Sequence number continues from the highest entry in FCB after reboot; boot epoch increments whenever the sequence restarts (e.g. empty FCB).

### Hardware flash layout (16 MB)

| Partition | Size |
|---|---|
| MCUboot | 64 KB |
| slot0 | 4 MB |
| slot1 | 4 MB |
| settings | 64 KB |
| reading_buffer | 1 MB |
| free | remainder |

Also kept: Espressif `sys` (64 KB after MCUboot) and a 64 KB `slot0_appcpu` placeholder that the Zephyr ESP32-S3 SoC code requires. Offsets live in `boards/esp32s3_devkitc_esp32s3_procpu.overlay`.

USB flashing only for now; layout is MCUboot-ready for later OTA.

## MQTT contract (for the Webapp)

- Device id: `heating_buffer_<mac>`, MAC as 12 lowercase hex chars, e.g. `heating_buffer_a1b2c3d4e5f6`.
- Topics: `heating/<device-id>/reading`, `heating/<device-id>/status`, `heating/<device-id>/online`.
- `reading` JSON: device id, boot epoch, sequence number, timestamp (UTC), `top`, `middle`, `bottom` in °C or `null`.
- QoS 1, at-least-once: Webapp dedups on (device id, boot epoch, sequence number) and must accept late, out-of-order-in-real-time arrivals ordered by timestamp.
- `status`: firmware version, uptime, Reading Buffer fill level, Wi-Fi RSSI, failed Measuring Points.
- Plain MQTT with username/password; TLS out of scope for now.

## Configuration

- Wi-Fi SSID/PSK, broker host/port/credentials: compile-time via an uncommitted Kconfig overlay.
- Measuring Point → DS18B20 ROM mapping: app-specific devicetree binding `heating,measuring-point` (`position`, `sensor`, `rom-id`); ROMs applied at boot via `SENSOR_ATTR_W1_ROM`. Shell command scans the bus and prints ROMs.
- Reading interval: Kconfig (default 300 s).

## Simulation

- `heating,sim-temperature` sensor driver, one instance per Measuring Point, fed by the **Tank Model**: stratified temperatures (Top > Middle > Bottom), Firing heats top-down over ~1–2 h tank time, slow decay, small noise; auto-Firing when Top drops below a threshold.
- Shell: trigger a Firing, override a Measuring Point's temperature, mark a sensor failed.
- Always real-time (no `--no-rt`: NSOS timeouts would misfire).

## Build & workspace

- Zephyr workspace application; `west.yml` pins Zephyr v4.5 with an allowlist of modules (Espressif HAL only).
- `.devcontainer/` on the Zephyr CI image; `docker compose` adds Mosquitto.
- Host tests: `native_sim` + Twister, simulated flash (FCB wrap, restart recovery, sequence/epoch, JSON format).

## Out of scope

Solar Thermal, on-device statistics/alarms/display, TLS, OTA, runtime configuration, battery operation.
