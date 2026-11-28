# 04 — SNTP time sync

Status: ready
Blocked by: 01

## What
- SNTP at boot; sensor task does not take Readings until first sync.
- Daily resync.
- Align Readings to wall-clock interval boundaries (5-minute marks on hardware).
- native_sim via native offloaded sockets.

## Done when
- On native_sim, first Reading appears only after sync and timestamps are UTC wall-clock.

## Comments
