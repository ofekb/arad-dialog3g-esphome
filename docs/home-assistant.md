# Home Assistant

The ESPHome device gives you one total counter plus three binary sensors. Everything below is built on top in HA itself — no YAML needed, all of it from **Settings → Devices & services → Helpers**. The YAML forms are given too for those who keep a `configuration.yaml`.

Entity IDs below assume you renamed the ESPHome entities to `sensor.water_meter_reading`, `binary_sensor.water_flowing`, `binary_sensor.water_meter_leak_flag`, `binary_sensor.water_meter_battery_low` (Settings → Entities → pick → cog → Entity ID).

## 1. Daily and monthly consumption — Utility Meter

Two **Utility Meter** helpers on `sensor.water_meter_reading`, cycle *daily* and *monthly*. Leave *periodically resetting* **off** (the reading is a lifetime total) and turn *always available* on, so a few minutes without packets don't blank the sensor.

```yaml
utility_meter:
  water_daily:
    source: sensor.water_meter_reading
    cycle: daily
    periodically_resetting: false
    always_available: true
  water_monthly:
    source: sensor.water_meter_reading
    cycle: monthly
    periodically_resetting: false
    always_available: true
```

The unit stays m³ (0.001 resolution = liters). For a liter display use a template: `{{ (states('sensor.water_daily') | float(0) * 1000) | round(0) }}`.

## 2. Flow in L/min — Derivative + Template

A **Derivative** helper on the reading: unit prefix `m` (milli → liters), time unit `min`, time window **2 min** (the meter ticks every ~18 s; a shorter window is noisy), max sub-interval 2 min. Then a **Template sensor** that rounds it:

```yaml
sensor:
  - platform: derivative
    name: water_flow_raw
    source: sensor.water_meter_reading
    unit_prefix: m
    unit_time: min
    time_window: "00:02:00"
    max_sub_interval: "00:02:00"

template:
  - sensor:
      - name: "Water flow"
        unique_id: water_flow
        unit_of_measurement: "L/min"
        state_class: measurement
        icon: mdi:water-pump
        state: "{{ states('sensor.water_flow_raw') | float(0) | round(1) }}"
```

Note the derivative lags ~2 minutes behind reality and keeps showing a flow for a couple of minutes after the tap closes. For a *right now* indicator use `binary_sensor.water_flowing` from the ESP instead — it flips the moment a packet shows a larger reading than the previous one (18 s granularity) and clears on the next unchanged packet.

## 3. Energy dashboard

Settings → Dashboards → Energy → **Water consumption** → add `sensor.water_meter_reading`. It has `device_class: water`, `state_class: total_increasing` and unit m³, which is exactly what the Energy panel wants. Statistics start accumulating at the next full hour; the first bars appear after that.

## 4. Leak alert — automation

Two conditions: flow at night (01:00–05:30) for 30 minutes straight, or any flow for 3 hours straight, both of which are hard to produce legitimately. Sends a time-sensitive push with a tag so repeated alerts replace each other.

```yaml
alias: "Water – possible leak"
mode: single
triggers:
  - trigger: numeric_state
    entity_id: sensor.water_flow
    above: 0
    for: "00:30:00"
    id: night
  - trigger: numeric_state
    entity_id: sensor.water_flow
    above: 0
    for: "03:00:00"
    id: long
conditions:
  - condition: or
    conditions:
      - condition: trigger
        id: long
      - condition: and
        conditions:
          - condition: trigger
            id: night
          - condition: time
            after: "01:00:00"
            before: "05:30:00"
actions:
  - action: notify.mobile_app_your_phone
    data:
      title: "Water: possible leak"
      message: >-
        Water has been flowing for a while — {{ states('sensor.water_flow') }} L/min,
        meter at {{ states('sensor.water_meter_reading') }} m³.
      data:
        tag: water-leak
        push:
          interruption-level: time-sensitive
```

A simpler third trigger: `binary_sensor.water_meter_leak_flag` turning `on` — the meter's own leak detection (continuous flow over a long period, typically 24 h). It's slower but needs no helpers at all.

## 5. Dashboard card

Any card works; a minimal tile that shows the counter in m³ and today's liters:

```yaml
type: vertical-stack
cards:
  - type: tile
    entity: sensor.water_meter_reading
    name: Water meter
    icon: mdi:water
  - type: horizontal-stack
    cards:
      - type: statistic
        entity: sensor.water_meter_reading
        period: { calendar: { period: day } }
        stat_type: change
        name: Today
      - type: statistic
        entity: sensor.water_meter_reading
        period: { calendar: { period: month } }
        stat_type: change
        name: This month
  - type: conditional
    conditions:
      - condition: state
        entity: binary_sensor.water_flowing
        state: "on"
    card:
      type: markdown
      content: "💧 Water flowing now — {{ states('sensor.water_flow') }} L/min"
```

The `statistic` cards read long-term statistics, so they too start working an hour after the entity is first seen.
