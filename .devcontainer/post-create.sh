#!/usr/bin/env bash
# Sets up the west workspace in /work (a named volume) around this repository.
# Safe to run again: it only initialises once and then updates.
set -euo pipefail

WORKSPACE=/work
APP_DIR="$WORKSPACE/heating-buffer-monitor"

# Docker creates the named volume's root as root:root.
sudo chown "$(id -u):$(id -g)" "$WORKSPACE"

cd "$WORKSPACE"
if [ ! -d .west ]; then
  west init -l "$APP_DIR"
fi

west update --narrow --fetch-opt=--depth=1
west zephyr-export

# Python requirements: already installed in the image's venv (/opt/python/venv).

# Espressif binary blobs (Wi-Fi/BLE libraries), needed for the hardware build.
west blobs fetch hal_espressif

echo
echo "Workspace ready. Try:"
echo "  west build -p -b native_sim/native/64 -d build/sim && build/sim/zephyr/zephyr.exe"
echo "  west build -p -b esp32s3_devkitc/esp32s3/procpu -d build/esp32s3"
