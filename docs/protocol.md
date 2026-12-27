# Arad Dialog 3G — protocol notes

Everything here comes from [assafms/Dialog3g-Decoder](https://github.com/assafms/Dialog3g-Decoder) and the rtl_433 work ([PR #2984](https://github.com/merbanan/rtl_433/pull/2984), [discussion #3414](https://github.com/merbanan/rtl_433/discussions/3414)), plus what we observed with this receiver on a 2021 Sonata. Read those for the full story; this page is the summary you need to use and debug the component.

## Radio

| | |
| --- | --- |
| Frequency | **916.3 MHz** (Israel). 868 MHz variants exist elsewhere — change the frequency registers in `initXl4432Registers` |
| Modulation | 2‑FSK, ±175 kHz deviation |
| Data rate | 59.45 kbit/s, Manchester coded (zero-bit = 10) |
| RX bandwidth | ~600 kHz |
| Preamble / sync | 7 nibbles of preamble, sync word `0x3E 0x69` |
| Packet | 21 bytes, fixed length, no CRC (validation is the LFSR field below) |
| Period | every ~18 s on our 2021 Sonata; older docs say ~30 s |

The meter only transmits. There is no documented downlink, and 916 MHz is not an amateur or licence-free band in Israel — this component never puts the Si4432 into TX mode.

## Packet layout

Example packet from our meter (sniff log, hex):

```
0A EC 7A C8 4B 76 C3 DF 00 40 EF 77 14 00 0C 17 E1 5C 26 A0 F0
```

| Bytes | Example | Meaning |
| --- | --- | --- |
| 0–1 | `0A EC` | constant header |
| 2 | `7A` | varies — seems to be a sequence / timing byte |
| 3 | `C8` | constant |
| 4 | `4B` | flags: bit 5 = alarm, bit 7 = reboot; low bits constant |
| 5–7 | `76 C3 DF` | **meter serial, little-endian** (see below) |
| 8–9 | `00 40` | meter group: `0x0040` = Sonata (counter in **liters**); `0x0000` = older meters (counter in 10 L) |
| 10–12 | `EF 77 14` | reading, 24-bit little-endian: `0x1477EF` = 1,341,423 L → 1341.423 m³ |
| 13 | `00` | 0 |
| 14 | `0C` | status: bit 3 = battery OK, bit 2 = no leak (so `0x0C` = everything fine) |
| 15–19 | `17 E1 5C 26 A0` | 40-bit validation field — the payload scrambled through an LFSR; used to detect and correct up to 3 bit errors |
| 20 | `F0` | trailer |

## Serial number byte order

The serial printed on the meter (and on the barcode) is the 24-bit ID in decimal. Ours is **14664566 = 0xDFC376**, and on air it appears as **`76 C3 DF`** — least significant byte first. All ten neighbouring meters we hear follow the same pattern (IDs `xx xx DF` / `xx xx DE`, i.e. 14.59–14.66 M, the same production batch).

The upstream README is ambiguous about this, so in this port `meter_id` takes the **printed serial as hex** (`"0xDFC376"`) and the component reverses it internally. If you port the filter elsewhere, compare `packet[5..7]` against the serial's bytes in reverse order.

## Validation and correction

Bytes 15–19 are computed from the payload with a 40-bit LFSR and a constant offset (`0x6FF11521E8`). On reception the component recomputes the field; a mismatch yields a syndrome that identifies single, double or triple bit flips anywhere in the packet, which are corrected (`[F1]`, `[F2]`, `[F3]` in the log) — more than that and the packet is dropped (`[BAD]`). This is the part of the component taken verbatim from assafms/Dialog3g-Decoder; see `Xl4432::validatePacket()`.

In practice, 3–4 m from the meter through a floor, ~80 % of our own packets arrive clean and almost all the rest are `F1`. Neighbours further away are mostly `F2`/`F3`/`BAD`.

## Log vocabulary

```
[OK]  reading=1341.514 pkt=0AEC...    clean packet from your meter
[F1]  ... [F3]                         1–3 bits corrected, published
[2PK]                                  valid packet with a second one queued behind it (collision) — published
[BAD]                                  uncorrectable, dropped
[NS]                                   non-standard packet, dropped
Other meter: 0AEC...                   valid packet from another serial (debug level only; not decoded, not published)
Pkts=120 Valid=95 Fix1=18 ...          running statistics, every 10 packets
```

## Si4432 setup

Register values are in `Xl4432::initXl4432Registers()`: 916.3 MHz carrier, FSK, Manchester with inverted zero, 59.45 kbps, fixed 21-byte packet, no CRC, sync `3E 69`, 600 kHz IF filter, AGC on. The component checks the device type/version registers (`0x08` / `0x06`), issues a software reset, loads the table and leaves the chip in RX; the packet-ready interrupt (nIRQ, active low) is polled from ESPHome's `loop()`, the FIFO is read over SPI and RX is re-armed. Every 15 s it verifies RX is still enabled (the Si4432 occasionally drops out after a FIFO overflow).

## Very old meters

2012-era meters (Carmel) transmit a damaged preamble that the Si4432 won't lock to. The upstream project's workaround — programming the meter's own ID as the sync word — is kept here as `id_as_sync: true`. Not tested on our hardware.
