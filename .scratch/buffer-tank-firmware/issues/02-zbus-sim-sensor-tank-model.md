# 02 — zbus Reading channel, sim sensor driver, Tank Model

Status: ready
Blocked by: 01

## What
- zbus channel `reading` (Top/Middle/Bottom with missing flag).
- `heating,measuring-point` binding (`position`, `sensor`, `rom-id` optional for sim).
- `heating,sim-temperature` sensor driver fed by the Tank Model (stratification, Firing heat-up, decay, noise, auto-Firing threshold).
- Shell: `tank fire`, `tank set <position> <°C>`, `tank fail <position>`.
- Sensor task: Kconfig interval (300 s default, 10 s on native_sim), Tank Model advances 5 min per Reading.

## Done when
- On native_sim, Readings are published every 10 s and logged; a failed Measuring Point shows as missing.

## Comments
