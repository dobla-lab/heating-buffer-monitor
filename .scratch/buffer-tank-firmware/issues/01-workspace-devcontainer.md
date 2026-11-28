# 01 — Workspace, dev container, Mosquitto, flash layout

Status: ready
Blocked by: —

## What
- West workspace application: `west.yml` pinning Zephyr v4.5, module allowlist (Espressif HAL).
- `.devcontainer/` on the Zephyr CI image; `docker-compose.yml` with Mosquitto (username/password).
- Skeleton app that boots and logs on `native_sim` and builds for `esp32s3_devkitc/esp32s3/procpu`.
- Hardware flash layout overlay (spec: MCUboot 64 KB, 2× 4 MB slots, settings 64 KB, reading_buffer 1 MB); native_sim overlay with a reading_buffer partition.
- Uncommitted Kconfig overlay template for Wi-Fi/broker settings (`.gitignore`d, with a committed `.example`).
- Confirm by running whether native_sim wipes `flash.bin` at start (ADR-0003); report upstream if so.

## Done when
- Both targets build inside the container; native_sim runs and logs.
- Erase-at-start behaviour confirmed and noted on ADR-0003.

## Comments
