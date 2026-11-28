# Simulation runs in a Linux container on Zephyr v4.5, as 64-bit native_sim

Development targets the **Simulation** before the real board, but `native_sim` and its offloaded-socket networking only run on Linux hosts. So the build and the **Simulation** run in a dev container (Zephyr CI image) next to a Mosquitto container, and only flashing the ESP32-S3 touches the macOS host. We pin Zephyr v4.5 for its newer ESP32-S3 support. The board target is `native_sim/native/64`, not the 32-bit default: on an Apple Silicon host the container is arm64, and the arm64 CI image has no x86 multilib toolchain to build 32-bit `native_sim` with.

## Consequences

- The simulated flash lives in `flash.bin` in the directory the simulator is launched from, and it persists across launches. The **Reading Buffer** therefore survives a simulator restart, so restart recovery can be checked by restarting. Pass `--flash_erase` to start with empty flash. This was verified by running `tests/sim_flash_persistence` on v4.5.0.
- Earlier drafts of this ADR said v4.5 wipes `flash.bin` at every start. That came from reading `flash_simulator.c`, where `flash_erase_at_start` is initialised to `true`. In fact the native simulator resets every on/off command-line option to `false` before parsing (`nsi_cmd_args_set_defaults`), so erasing happens only when `--flash_erase` is given.
- Emulating amd64 to get the 32-bit target was rejected: Rosetta cannot run 32-bit x86 code, and QEMU user-mode emulation would make every build and run slow.
