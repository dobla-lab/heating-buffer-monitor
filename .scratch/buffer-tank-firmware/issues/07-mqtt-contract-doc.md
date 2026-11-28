# 07 — MQTT contract document for the Webapp

Status: ready
Blocked by: 05, 06

## What
- `docs/mqtt-contract.md`: topics, JSON schemas with examples for `reading`, `status`, `online`; QoS 1 at-least-once; dedup key (device id, boot epoch, sequence number); late arrivals expected; units and null semantics.
- Contract test asserting firmware JSON matches the documented examples.

## Done when
- Document reviewed; test passes.

## Comments
