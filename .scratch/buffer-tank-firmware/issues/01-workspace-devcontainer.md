# 01 — Workspace, dev container, Mosquitto, flash layout

Status: resolved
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

### 2026-11-28 — implementation (Claude)

Files written; **not yet built**. This Mac has no Docker or other container runtime, so neither target was built or run. The last two "Done when" items are still open.

What was checked without a container (against a v4.5.0 checkout):
- Both overlays preprocess and compile with `dtc` on top of `native_sim`, `native_sim_64` and `esp32s3_devkitc_procpu`. Zephyr's `edtlib` accepts them against the in-tree bindings. No partition overlaps; `zephyr,code-partition` → slot0; `zephyr,settings-partition` → settings (ESP32-S3).
- `ghcr.io/zephyrproject-rtos/ci:v0.29.4` exists for amd64 and arm64. It is the image Zephyr v4.5.0's own CI uses.
- `hal_espressif` is the manifest name in v4.5.0's `west.yml`.

Decisions taken here:
- **Simulation board is `native_sim/native/64`**, not `native_sim`. The arm64 CI image installs no `gcc-multilib`/i386 packages (`Dockerfile.base`, x86_64-only branch), so the 32-bit default cannot build on an Apple Silicon host. Spec updated. The overlay is `boards/native_sim_native_64.overlay`; Zephyr does not fall back to `native_sim.overlay` for a qualified target.
- ESP32-S3 layout keeps Espressif's `sys` partition (64 KB at 0x10000) and a 64 KB `slot0_appcpu_partition`. `soc/espressif/esp32s3/esp32s3-mp.c` uses that label unconditionally, so the build would fail without it.
- `secrets.conf` (already git-ignored) is the uncommitted Kconfig overlay. `CMakeLists.txt` adds it to `EXTRA_CONF_FILE` when it exists. The `CONFIG_APP_*` symbols are declared in `Kconfig`, so that overlay does not trip "undefined symbol".
- The dev container is the `dev` service in the root `docker-compose.yml`. The west workspace lives in a named volume at `/work`, with this repo bind-mounted inside it.

Erase-at-start (ADR-0003): confirmed **by code reading**, not by a run yet. In v4.5.0 `drivers/flash/flash_simulator.c`, `FLASH_SIMULATOR_INIT` statically sets `.flash_erase_at_start = !DT_INST_NODE_HAS_PROP(n, memory_region)`. That is `true` on native_sim. The `--flash_erase` command-line option is a switch that can only set it, never clear it. `flash_mock_init_native()` then memsets the mmapped `flash.bin` to the erase value. No existing upstream issue was found (searched GitHub for "flash_erase_at_start" and similar).

To finish (inside the container):
1. `west build -p -b native_sim/native/64 -d build/sim && build/sim/zephyr/zephyr.exe`: expect the boot line and the Reading Buffer at 0x100000 / 1024 KiB.
2. `west build -p -b esp32s3_devkitc/esp32s3/procpu -d build/esp32s3`
3. `tests/sim_flash_persistence/` (see its README): launch twice and expect `RESULT: ERASED` on the second launch. Then add the result to ADR-0003.
4. File upstream (draft below).

Draft upstream issue, "flash_simulator: native_sim always erases flash.bin at start, --flash_erase cannot be turned off":
> On v4.5.0, `FLASH_SIMULATOR_INIT` initialises `flash_erase_at_start` to `!DT_INST_NODE_HAS_PROP(n, memory_region)`, i.e. `true` on native_sim, and the `--flash_erase` option is a switch that can only set it. So the backing file given by `--flash=<path>` is wiped on every launch, and its content can no longer persist across runs (it did in v4.3). Expected: default to not erasing on `CONFIG_ARCH_POSIX` (erase only when `--flash_erase` is given), as before.

### 2026-11-28 — verified in the container (Claude)

Done-when met. The runs were on OrbStack, arm64, `ci:v0.29.4`.
- `native_sim/native/64` builds with no warnings. It boots and logs `Buffer Tank Monitor booted on native_sim/native/64`, `Reading Buffer partition: offset 0x100000, 1024 KiB`, then `alive` every 10 s.
- `esp32s3_devkitc/esp32s3/procpu` builds with 0 warnings: FLASH 136 KB of 16 MB, iram 11 %, dram 13 %. The generated `zephyr.dts` has the overlay's partition table.
- Fix found while building: Zephyr tries only qualified overlay names for `native_sim/native/64`, so `boards/native_sim.overlay` was ignored. It is renamed to `boards/native_sim_native_64.overlay`.

**Erase-at-start: the code reading above was wrong.** `tests/sim_flash_persistence` gave `ERASED/no marker` on the first launch, `PERSISTED` on the second, and `ERASED` with `--flash_erase`. The cause: before parsing the command line, the native simulator sets every on/off option's target to `false` (`scripts/native_simulator/native/src/nsi_cmdline_common.c`, `nsi_cmd_args_set_defaults`). That overrides the static `true` in `flash_simulator.c`. There is no regression, so nothing to report upstream; ignore the draft above. ADR-0003 and the spec are corrected.

