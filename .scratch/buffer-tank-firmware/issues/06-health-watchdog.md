# 06 — Health reporting and watchdog

Status: ready
Blocked by: 05

## What
- LWT `heating/<device-id>/online` (`online`/`offline`).
- Hourly `status`: firmware version, uptime, Reading Buffer fill, RSSI (n/a on sim), failed Measuring Points.
- Hardware watchdog fed by sensor and sender tasks (sim: Zephyr watchdog where available, else skip).

## Done when
- `status` and `online` visible in Mosquitto; killing the sim flips `online` to `offline`.

## Comments
