# Simulation runs in a Linux container on Zephyr v4.5, with flash wiped at start

Development targets the **Simulation** (`native_sim`) before the real board, but `native_sim` and its offloaded-socket networking only run on Linux hosts, so the build and the **Simulation** run in a dev container (Zephyr CI image) alongside a Mosquitto container; only flashing the ESP32-S3 touches the macOS host. We pin Zephyr v4.5 even though, by code reading, its flash simulator erases the backing `flash.bin` at every start (a regression since v4.4; v4.3 persisted), because the newer ESP32-S3 support matters more than persistence across manual simulator restarts.

## Considered Options

- Pin v4.3 to keep flash persistence: rejected, older ESP32-S3 support for both targets.
- Carry a one-line patch via a Zephyr fork in `west.yml`: rejected, maintenance cost for a convenience.

## Consequences

- Every **Simulation** launch starts with an empty **Reading Buffer**; restart recovery is verified by host tests that re-initialise storage within one process, not by restarting the simulator.
- Verify the erase-at-start behaviour by running it, and report it upstream; revisit this ADR when it is fixed.
