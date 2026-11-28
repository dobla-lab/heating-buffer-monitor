# 08 — Hardware target: DS18B20 on ESP32-S3

Status: ready
Blocked by: 02

## What
- DevKitC-1 overlay: `zephyr,w1-gpio` on GPIO 4 (open drain), three `maxim,ds18b20` nodes, `heating,measuring-point` nodes with `rom-id`.
- Apply ROMs at boot via `SENSOR_ATTR_W1_ROM`; shell command to scan bus and print ROMs.
- Wi-Fi connection from uncommitted overlay; PSRAM disabled.
- Keep building in CI/container from the start; flashing when ready. Fallback to `zephyr,w1-serial` if readings fail under Wi-Fi.

## Done when
- Build passes from 01 onward; on the board, three temperatures read correctly with Wi-Fi active.

## Comments
