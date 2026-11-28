# 03 — Reading Buffer on FCB + host tests

Status: ready
Blocked by: 02

## What
- Storage task subscribing to `reading`; FCB append; publishes `reading_stored`.
- Sequence number continuing from highest FCB entry; boot epoch in settings, incremented when sequence restarts.
- Delivery cursor persisted in settings; oldest overwritten when full.
- Twister tests on native_sim: append/iterate, wrap-around, restart recovery (re-init in-process), epoch bump on empty FCB.

## Done when
- Tests pass in the container.

## Comments

### 2026-11-28 — note from 01 (Claude)

ADR-0003 is corrected: native_sim keeps `flash.bin` across launches on v4.5.0, and `--flash_erase` empties it. In-process re-init is still a good way to test restart recovery under Twister. A real simulator restart is now possible too, for a manual check.

