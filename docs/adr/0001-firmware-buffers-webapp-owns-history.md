# Firmware only buffers Readings; the Webapp owns history and analysis

The firmware measures, buffers and delivers raw **Readings** and nothing else: the **Reading Buffer** on flash exists only to bridge Wi-Fi or **Broker** outages (sized for ~30 days, oldest overwritten when full) and is not a long-term history. All history, statistics and the **Firing Recommendation** live in the separate **Webapp**, so the analysis can evolve without reflashing the device and the firmware stays small.

## Consequences

- There is no way to read historical data off the device; if the **Webapp** loses data, the device cannot restore it beyond what is still in the **Reading Buffer**.
- The MQTT message contract documented in this repo is the only interface between the two repositories.
