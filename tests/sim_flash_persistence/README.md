# Simulation flash persistence check (ADR-0003)

Writes a marker into the Reading Buffer partition, then exits. A second launch
in the same directory reports whether the marker survived in `flash.bin`.

```sh
west build -p -b native_sim/native/64 -d build/flashcheck tests/sim_flash_persistence
cd build/flashcheck
rm -f flash.bin
./zephyr/zephyr.exe                # first launch: no marker (fresh file)
./zephyr/zephyr.exe                # second launch: PERSISTED (observed on v4.5.0)
./zephyr/zephyr.exe --flash_erase  # ERASED
```
