# Arad Dialog 3G water meter → Home Assistant (ESP32‑C6 + XL4432)

Read your **Arad Sonata / Dialog 3G** radio water meter — the one most Israeli water utilities install — straight into Home Assistant, with a **$2 radio module glued to the back of a $4 ESP32‑C6**. No cloud, no contact with the meter, receive only.

What you get in Home Assistant, updated every ~18 seconds, from ~3–4 m through a floor:

| Entity | What it is |
| --- | --- |
| `sensor.water_meter_reading` | the meter's own counter, m³ with **liter** resolution — matches the LCD digit for digit |
| `binary_sensor.water_flowing` | water is being drawn *right now* (the reading grew since the previous packet) |
| `binary_sensor.water_meter_leak_flag` | the meter's own leak flag (it sets it after prolonged continuous flow) |
| `binary_sensor.water_meter_battery_low` | the meter's own battery flag |

Plus, with a few HA helpers (see [docs/home-assistant.md](docs/home-assistant.md)): daily / monthly consumption, flow in L/min, the Energy dashboard's water panel, and a night-time leak alert.

<p align="center">
  <img src="docs/images/assembled-side-antenna.jpg" width="46%" alt="XL4432 mounted back-to-back on an ESP32-C6 Super Mini, spring antenna up">
  <img src="docs/images/meter-arad-sonata.jpg" width="31%" alt="Arad Sonata water meter in its pit">
</p>

## How it works

The Dialog 3G meter is a one-way beacon: every ~18 s (older meters ~30 s) it transmits a 21-byte FSK packet on **916.3 MHz** (868 MHz in some countries) with its serial number, the reading and two status flags. A Si4432 transceiver (sold as the **XL4432‑SMT** module) tuned to that frequency receives the packets; the ESP validates them against the meter's 40-bit scramble field (corrects up to 3 flipped bits), picks the packet of *your* serial number and publishes the reading over ESPHome's native API.

The protocol was reverse-engineered by [assafms/Dialog3g-Decoder](https://github.com/assafms/Dialog3g-Decoder) (and the rtl_433 community). This repo is a port of that decoder to ESPHome's native SPI/GPIO API so it builds on **any ESP** (the original targets ESP8266/Arduino), plus the hardware recipe, the live-flow / leak / battery sensors and the Home Assistant side.

## Parts

| Part | ~Price | Notes |
| --- | --- | --- |
| XL4432‑SMT, **915 MHz version** (Si4432) | $2 | the 433 MHz version has the wrong matching network; get the 868/915 one, spring antenna included |
| ESP32‑C6 Super Mini | $4 | any ESP32 works; the C6 build here uses ESP‑IDF |
| 7 short pieces of stiff wire | – | cut resistor legs are perfect |
| hot glue or Kapton tape | – | insulation between the two boards |

Any other ESP32 (or an ESP8266) works too — only the pin numbers in the YAML change.

## Build

![wiring](docs/images/wiring.png)

The module lies on the C6's back, component side up, its castellated pin row along the C6's right column. The rows are nearly the same length (12 × 1.27 mm vs 7 × 2.54 mm), so every module pin meets its C6 neighbour **in order, with no crossings**: NIRQ→14, NSEL→15, SCLK→18, SDI→19, SDO→20, VDD→3V3, GND→GND. SDN is simply solder-bridged to the GND pin next to it. Full step-by-step, photos and the antenna-pad gotcha: **[docs/hardware.md](docs/hardware.md)**.

## Flash

1. Copy `components/` and `water-meter.yaml` into your ESPHome config folder (next to your other YAMLs). Copy `secrets.yaml.example` to `secrets.yaml`.
2. Put your meter's serial number in `meter_id`, as hex: `14664566` → `"0xDFC376"` (`printf '0x%X\n' 14664566`). Use the number printed on the meter — the component converts it to the over-the-air byte order itself.
3. First flash over USB (`esphome run water-meter.yaml`, or the ESPHome dashboard → Install). You should see:
   ```
   [I][xl4432_spi_sensor]: Si4432 found (type 0x08, version 0x06)
   ```
   If it says *not found*, it's wiring (SPI, 3.3 V, SDN→GND), not radio.
4. **Finding your meter.** Uncomment `packet_sniff: true`, flash, hold the board near the meter and watch the log. Within a minute you'll see lines like
   ```
   [I][sniff]: 0AEC7AC84B76C3DF0040EF7714000C17E15C26A0F0
   ```
   from every meter in range (ours heard ten). Bytes 5–7 are the serial, **least significant byte first**: our `14664566 = 0xDFC376` shows up as `76 C3 DF`. Bytes 8–9 `0040` = Sonata (liters); bytes 10–12 are the reading, little-endian (`EF7714` → `0x1477EF` = 1,341,423 L).
5. Remove `packet_sniff`, flash again. Every validated packet logs as `[OK] reading=1341.423 …` (`F1`–`F3` = bit errors corrected, `BAD` = dropped; ~80 % clean is normal). Add the device in Home Assistant and you're done.

## Home Assistant

Daily/monthly utility meters, L/min flow, the Energy dashboard water source and a leak-alert automation are in **[docs/home-assistant.md](docs/home-assistant.md)**.

## Protocol notes

Frequency, modulation, packet layout and what we learned about the serial-number byte order are in **[docs/protocol.md](docs/protocol.md)**.

## Receive only

The Si4432 can transmit, and 916 MHz is not a licence-free band in Israel (nor an amateur one). This component never enables TX, and the meter has no documented receive path anyway. Don't.

## Credits

- [assafms/Dialog3g-Decoder](https://github.com/assafms/Dialog3g-Decoder) — the decoder, the LFSR validation and the register setup this component is ported from.
- [rtl_433 protocol 260](https://github.com/merbanan/rtl_433/pull/2984) and [discussion #3414](https://github.com/merbanan/rtl_433/discussions/3414) — the original protocol analysis and the Sonata (liters) variant.
- [danstr1/Arad-Meter-Home-Assistant-ESP32](https://github.com/danstr1/Arad-Meter-Home-Assistant-ESP32) — the same idea on a Heltec LoRa board.

Not affiliated with Arad Ltd. See [LICENSE](LICENSE).

[עברית](README.he.md)
