# Buffer Tank Monitor — firmware

Zephyr firmware for an ESP32-S3 that takes **Readings** of a heating **Buffer Tank** and delivers them to an MQTT **Broker**. Vocabulary: [`GLOSSARY.md`](GLOSSARY.md). Decisions: [`docs/adr/`](docs/adr/). Spec and tickets: [issue #9](https://github.com/dobla-lab/heating-buffer-monitor/issues/9) and its sub-issues.

## Dev container

Building and the **Simulation** run in a Linux container (ADR-0003). Open the repo in VS Code and choose **Reopen in Container**, or use the CLI:

```sh
docker compose up -d
docker compose exec dev bash .devcontainer/post-create.sh   # first time only
docker compose exec dev bash
```

The west workspace (Zephyr v4.5.0 + Espressif HAL) is created in the `zephyr-workspace` volume at `/work`, with this repo at `/work/heating-buffer-monitor`.

A Mosquitto Broker runs alongside it at `mosquitto:1883` (from the Mac: `localhost:1883`). Username `heating`, password `heating-dev`. Override them with `MQTT_USERNAME`/`MQTT_PASSWORD`.

## Build and run

Inside the container:

```sh
# Simulation
west build -p -b native_sim/native/64 -d build/sim
build/sim/zephyr/zephyr.exe

# Hardware (ESP32-S3-DevKitC-1 N16R8)
west build -p -b esp32s3_devkitc/esp32s3/procpu -d build/esp32s3
```

The Simulation uses the 64-bit `native_sim` variant because the arm64 container has no 32-bit x86 toolchain.

Flash from the macOS host over USB (the image goes at offset 0, Simple Boot):

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodem* write_flash 0x0 build/esp32s3/zephyr/zephyr.bin
```

The Simulation reaches the network through the container (native offloaded sockets) and takes its first **Reading** only once it has the time from `pool.ntp.org`, so it needs internet access; without it, it retries every 30 s. Then a **Reading** is taken and logged at every 10 s mark of UTC; the **Simulated Tank**'s time runs 30× faster than uptime, so that is 5 minutes of tank time. Each stored **Reading** is then delivered to the **Broker** on `heating/heating_buffer_020000000001/reading` (the Simulation's fixed device id), oldest first: while the **Broker** is unreachable they wait in the **Reading Buffer** and follow once it is back. The **Broker** needs the credentials from `secrets.conf` (see below). To watch them arrive:

```sh
docker compose exec mosquitto sh -c 'mosquitto_sub -u "$MQTT_USERNAME" -P "$MQTT_PASSWORD" -t "heating/#" -v'
```

The variables are expanded inside the Mosquitto container, so the command uses the credentials the Broker was started with.

The Simulation's shell is on a pseudo-terminal (the simulator prints which one); start it with `-uart_stdinout` to type into the simulator's own terminal instead.

```
tank set middle 50        # set a Measuring Point's temperature once
tank fail bottom          # Bottom is missing from the following Readings
tank fail bottom off      # ... until switched off
```

## Tests

```sh
west twister -T tests -p native_sim/native/64
```

## Local settings

Wi-Fi and Broker settings are compile-time Kconfig. Copy `secrets.conf.example` to `secrets.conf` (git-ignored) and fill it in; the build picks it up automatically.
