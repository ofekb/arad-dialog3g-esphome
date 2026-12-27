# Hardware

## Parts

| Part | Notes |
| --- | --- |
| **XL4432‑SMT, 915 MHz version** | Si4432 transceiver module, ~16.5 × 17 mm, 12 castellated pins at 1.27 mm pitch, spring antenna included. The chip tunes 240–930 MHz, but the matching network and the spring are band-specific: buy the **868/915** version, not 433. |
| **ESP32‑C6 Super Mini** | 18 × 27 mm, USB‑C. Any ESP32/ESP8266 works; the pins below are for the C6. |
| stiff wire | 7 stubs of 3–5 mm (cut resistor legs) |
| hot glue or Kapton | both boards have exposed pads on their backs — they must not touch |

Power: the module runs from the C6's 3V3 pin (RX draws ~18 mA). **Never 5 V on VDD or the SPI lines.**

## Pinout of the module

Printed on the back of the XL4432‑SMT, top to bottom along the castellated edge:

`GND · SDN · NIRQ · NSEL · SCLK · SDI · SDO · VDD · GPIO2 · GPIO1 · GPIO0 · GND`

and two pads on the opposite corner: **ANT** and **GND** (unlabelled — see below).

<img src="images/xl4432-back-pinout.jpg" width="48%" alt="XL4432 back with pin labels"> <img src="images/xl4432-front.jpg" width="48%" alt="XL4432 front with the spring antenna">

## Wiring (ESP32‑C6 Super Mini)

| XL4432 pin | ESP32‑C6 | YAML | Function |
| --- | --- | --- | --- |
| GND (top) | – | | solder-bridge to SDN |
| SDN | – | | solder-bridge to the GND above it — SDN low keeps the radio on; left floating the module is off and SPI never answers |
| NIRQ | GPIO14 | `irq_pin` | packet-ready interrupt, active low (polled in `loop()`, no ISR) |
| NSEL | GPIO15 | `cs_pin` | chip select |
| SCLK | GPIO18 | `spi: clk_pin` | |
| SDI | GPIO19 | `spi: mosi_pin` | |
| SDO | GPIO20 | `spi: miso_pin` | |
| VDD | 3V3 | | |
| GPIO2 / GPIO1 / GPIO0 | – | | not connected |
| GND (bottom) | GND | | the only ground that needs a wire |
| ANT | spring | | 915 MHz spring, or a straight 8.2 cm wire (¼ λ at 916.3 MHz) |

GPIO15 is a strapping pin on the C6 and carries the blue LED on some Super Mini boards. As chip select that's harmless — the module doesn't drive it at boot, and the LED blinks briefly on every SPI access, which is a nice activity light. Avoid GPIO8/9 (strapping) and GPIO12/13 (USB).

![wiring](images/wiring.png)

## Back-to-back assembly

The module's pin row (12 × 1.27 mm = 14 mm) is almost exactly as long as the C6's right column from pin 14 to GND (7 × 2.54 mm = 15 mm), so when the module lies on the C6's back with its row along that column, every pin meets its C6 neighbour in order and no jumper crosses another.

1. Lay the C6 back up, USB at the bottom. Put a **thin** layer of hot glue (or a piece of Kapton) on its back — the C6 has exposed test pads there (21/22/23/12/13), the module's back is full of vias.
2. Flip the module over like a page and lay it on the glue: pin row along the C6's right column, between pin 14 and GND; the ANT corner ends up at the bottom-left, next to the USB connector and away from the C6's Wi‑Fi antenna at the top.
3. Solder-bridge the two topmost castellations (GND + SDN).
4. For each of the 7 connections: a stub of stiff wire into the castellation, bent over to the neighbouring C6 hole, soldered from the C6's front.
5. Solder the spring into the **ANT** pad and bend it to leave the board at the USB end (up or sideways — not along the Wi‑Fi antenna). Check a USB cable still fits.

<img src="images/c6-and-xl4432-backs.jpg" width="48%" alt="C6 back and XL4432 back side by side"> <img src="images/assembled-jumpers-side.jpg" width="48%" alt="assembled, jumper stubs visible">

<img src="images/assembled-top.jpg" width="48%" alt="assembled, top view"> <img src="images/assembled-c6-side.jpg" width="48%" alt="assembled, C6 side">

## The ANT pad

The two antenna pads carry no silkscreen. The **tall pad with two small vias in it is GND** (the vias stitch it to the ground plane — an RF pad never gets those); the **small separate pad at the very corner, with a single hole, is ANT**. A multimeter settles it in a second: the tall pad beeps to GND, the corner pad doesn't.

<img src="images/ant-pad.png" width="40%" alt="ANT vs GND pads on the XL4432">

The ANT pad sits right above C6 pin 17 — keep the spring's leg clear of the purple board.

## Range

Dialog 3G is built for drive-by reading from the street, so the signal is strong. Ours reads reliably from a room directly above the meter, ~3–4 m through a concrete floor, and hears about ten neighbours' meters as well. What hurts is a metal lid on the meter pit and an antenna lying flat against the board. If `[BAD]` outnumbers `[OK]`, move the board, stand the spring up, or go to a straight 8.2 cm wire / an external 915 MHz antenna on an SMA pigtail.

## Sanity checks

- At boot the log must say `Si4432 found (type 0x08, version 0x06)`. Register 0x00 of a Si4432 reads 0x08, 0x01 reads 0x06 on rev B1. *Not found* = SPI wiring, 3.3 V, or SDN not grounded.
- `packet_sniff: true` and no `[sniff]` lines at all in 3 minutes next to the meter = antenna / ANT pad.
- Lines from neighbours but never your serial: check the byte order (see [protocol.md](protocol.md)); very old meters (2012 Carmel) have a damaged preamble — see the `id_as_sync` option, documented in the upstream project.
