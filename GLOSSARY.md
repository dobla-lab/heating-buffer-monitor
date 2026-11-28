# Buffer Tank Monitor

Firmware for an ESP32-S3 that measures the temperature layers of a heating **Buffer Tank** and delivers **Readings** to a **Broker**, so that a separate **Webapp** can decide when the **Wood-Fired Boiler** should be fired again.

## Heating system

**Buffer Tank**:
An insulated water store that holds heat from the **Wood-Fired Boiler** in temperature layers, hot at the top and cold at the bottom.
_Avoid_: Puffer, Pufferspeicher, storage tank, accumulator

**Wood-Fired Boiler**:
The boiler that burns wood batches to heat the **Buffer Tank**; currently its only modeled heat source.
_Avoid_: Ofen, oven, stove, furnace

**Firing**:
One batch of wood burned in the **Wood-Fired Boiler**, from lighting to burn-out.
_Avoid_: Heating cycle, burn

**Solar Thermal**:
A second heat source that also feeds the **Buffer Tank**; it exists physically but is deliberately not modeled yet.
_Avoid_: Solarthermie, solar

## Measurement

**Measuring Point**:
One fixed height on the **Buffer Tank** where a temperature is taken: **Top**, **Middle** or **Bottom**.
_Avoid_: Sensor, probe, channel

**Reading**:
The temperatures taken at all **Measuring Points** at one moment in wall-clock time; a **Measuring Point** whose temperature could not be taken is recorded as missing.
_Avoid_: Sample, measurement, data point

**Failed Measuring Point**:
A **Measuring Point** whose temperature could not be taken for a **Reading**; that **Reading** records it as missing.
_Avoid_: Broken sensor, dead probe, error value

## Delivery

**Reading Buffer**:
The **Readings** held on the device that are not yet **Delivered**; it bridges outages and is not a long-term history.
_Avoid_: Ringbuffer, log, history, archive

**Delivered**:
The state of a **Reading** once the **Broker** has confirmed receiving it.
_Avoid_: Sent, published, synced

**Broker**:
The MQTT message broker in the home network that receives **Readings** from the device.
_Avoid_: Server, backend, cloud

**Webapp**:
The separate application that keeps the long-term history of **Readings**, computes statistics, and produces the **Firing Recommendation**.
_Avoid_: Frontend, dashboard, backend

**Firing Recommendation**:
The **Webapp**'s advice on when the next **Firing** should happen.
_Avoid_: Alert, prediction, forecast

## Simulation

**Simulation**:
Running the firmware without the real board, with every **Measuring Point** fed by the **Simulated Tank** instead of a physical probe.
_Avoid_: Simulation mode, emulation, demo mode

**Simulated Tank**:
A simplified stand-in for the **Buffer Tank**, existing only in the **Simulation**, that produces layered temperatures, heats up during each **Firing** and cools down afterwards.
_Avoid_: Tank Model, fake sensor, mock, simulator
