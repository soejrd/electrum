> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../../hardware.md) and [current task board](../../../../../TASKS.md).

# Controller and GPIO

> **Architecture review — 26 October 2026:** the working direction is now an MCU-based instrument; see [MCU architecture review](../../../discrete-stm32/docs/hardware/mcu-direction.md). The Pi/Pico-specific wiring, selected boards and power/shutdown proposals below describe the previous prototype and require replacement before an MCU PCB is built. Physical panel and audio requirements remain unless explicitly revised.

[Hardware overview](../../../../../hardware.md)

## Selected controller — 26 October 2026

**STM32G0B1RCT6, LQFP64** replaces the Pico 2. Its 256 KB flash and 144 KB RAM provide the requested UI firmware margin over C071. H743IIT6 owns sequencing/audio and computer USB; G0B1 scans controls, drives LEDs, reads the volume pot and renders the OLED. Keep the 5×9 diode matrix; direct MCU scanning removes the MCP23017 from the new baseline. The complete simultaneous GPIO/alternate-function map remains schematic work; the Pico mapping below is retained solely as a historical wiring reference. See the [signal budget and architecture decision](../../../discrete-stm32/docs/hardware/mcu-direction.md#panel-mcu-pin-budget-and-display).

## Previous Pico prototype


**Selected MCU module: Raspberry Pi Pico 2 (RP2350, non-wireless), mounted on headers.** Use one MCP23017 for the button matrix as proposed below. The Pico module handles the fine-pitch MCU, flash, oscillator, and regulator; solder only its headers on the custom PCB.

The standard Pico 2 has 26 exposed GPIOs, sufficient with the matrix on an expander. Its RP2350 has ample processing capacity for these controls; audio remains on the Pi. No PSRAM is needed for this proposed UI: a 128×64 monochrome framebuffer is only 1,024 bytes. See [official Pico documentation and pinouts](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html).

## GPIO allocation

Use the shared GP4/GP5 I²C bus for the matrix expander and display. The assignment below adds encoder rotation and LED data while reserving both hardware UARTs. GPIO numbers are distinct from the Pico's physical header pin numbers; verify against the [official Pico 2 pinout](https://datasheets.raspberrypi.com/pico/Pico-2-Pinout.pdf).

| Function | GPIO | Physical Pico pins |
| --- | --- | --- |
| Pi UART0 TX / RX | GP0 / GP1 | 1 / 2 |
| Shared I²C0 SDA / SCL | GP4 / GP5 | 6 / 7 |
| Reserved MIDI UART1 TX / RX | GP8 / GP9 | 11 / 12 |
| LED data to AHCT input | GP27 | 32 |
| Encoder A/B signals | See table below | 18 inputs |
| Encoder 9 push switch | GP28 | 34 |

This uses all 26 exposed GPIOs, including the reserved MIDI pair and encoder 9 push switch. Further power-control signals need an expander assignment or a revised pin map. Pi and MIDI interface circuits are separate from the encoder inputs. Audio connects to the Pi, not these Pico pins. Display transfers must be scheduled/asynchronous so they do not stall matrix or encoder sampling on the shared control system.

### Encoder pin map

| Encoder | A → Pico GPIO (physical pin) | B → Pico GPIO (physical pin) |
| --- | --- | --- |
| 1 | GP2 (4) | GP3 (5) |
| 2 | GP6 (9) | GP7 (10) |
| 3 | GP10 (14) | GP11 (15) |
| 4 | GP12 (16) | GP13 (17) |
| 5 | GP14 (19) | GP15 (20) |
| 6 | GP16 (21) | GP17 (22) |
| 7 | GP18 (24) | GP19 (25) |
| 8 | GP20 (26) | GP21 (27) |
| 9 | GP22 (29) | GP26 (31) |

Each encoder C/common connects to GND. Each A/B input gets its own 10 kΩ pull-up to 3.3 V (18 resistors total). Encoder 1–8 push contacts remain in the diode matrix; encoder 9 push uses GP28 directly. See [encoder wiring](controls.md#encoder-rotation-wiring) for the one-encoder circuit.

## Complete 40-pin header overview

This is the current signal allocation, with the new standby power arrangement explicitly marked as proposed. Physical numbers follow the official Pico 2 pinout linked above; they are not Pi header numbers. The separate three-pad SWD connector is outside this 40-pin header.

| Physical pin | Pico signal | Project connection |
| --- | --- | --- |
| 1 | GP0 | UART TX → Pi RX |
| 2 | GP1 | UART RX ← Pi TX |
| 3 | GND | Common ground |
| 4 | GP2 | Encoder 1 A |
| 5 | GP3 | Encoder 1 B |
| 6 | GP4 | Shared I²C SDA: MCP23017, OLED, proposed ADS1115 |
| 7 | GP5 | Shared I²C SCL |
| 8 | GND | Common ground |
| 9 | GP6 | Encoder 2 A |
| 10 | GP7 | Encoder 2 B |
| 11 | GP8 | MIDI UART TX, reserved |
| 12 | GP9 | MIDI UART RX, reserved |
| 13 | GND | Common ground |
| 14 | GP10 | Encoder 3 A |
| 15 | GP11 | Encoder 3 B |
| 16 | GP12 | Encoder 4 A |
| 17 | GP13 | Encoder 4 B |
| 18 | GND | Common ground |
| 19 | GP14 | Encoder 5 A |
| 20 | GP15 | Encoder 5 B |
| 21 | GP16 | Encoder 6 A |
| 22 | GP17 | Encoder 6 B |
| 23 | GND | Common ground |
| 24 | GP18 | Encoder 7 A |
| 25 | GP19 | Encoder 7 B |
| 26 | GP20 | Encoder 8 A |
| 27 | GP21 | Encoder 8 B |
| 28 | GND | Common ground |
| 29 | GP22 | Encoder 9 A |
| 30 | RUN | Reset input; retain programming/reset access |
| 31 | GP26 / ADC0 | Encoder 9 B |
| 32 | GP27 / ADC1 | LED data → AHCT buffer |
| 33 | AGND | Analogue ground; common ground in this design |
| 34 | GP28 / ADC2 | Encoder 9 push switch |
| 35 | ADC_VREF | ADC reference; no external connection planned |
| 36 | 3V3 OUT | Pico-regulated 3.3 V for compatible control peripherals; verify load budget |
| 37 | 3V3_EN | Regulator enable; leave unconnected for normal operation |
| 38 | GND | Common ground |
| 39 | VSYS | Unswitched 5 V through SS14 (bar toward VSYS); see power.md |
| 40 | VBUS | USB VBUS; do not casually join to external 5 V or switched Pi supply |

The single-gang volume/power-control additions use the shared I²C bus, with no changes to direct Pico GPIO assignments. ADS1115 AIN0 reads master volume; AIN1/AIN2 are reserved for the proposed rocker and conditioned Pi safe-to-cut signals; AIN3 is spare/optional trim. MCP23017 GPA7 would command the power stage while GPB7 is spare again after removal of the external relay mute. See [master-volume wiring](../../../../hardware/audio.md#master-volume-control), [power proposals](proposals.md#2-rear-rocker-and-shutdown) and [codec mute sequencing](../../../../hardware/audio.md#muting-and-power-sequencing). The overall power/isolation schematic remains unfinished.

## Matrix expander

Use **MCP23017-E/SO**, SOIC-28, 1.27 mm lead pitch, or **MCP23017-E/SP**, through-hole DIP-28. The SOIC is a substantially larger-pitch package than LQFP64; DIP can be socketed. Do not accidentally select the smaller SSOP `/SS` package. [Microchip product and package options](https://www.microchip.com/en-us/product/mcp23017); [LCSC C47023 for SOIC](https://www.lcsc.com/product-detail/I-O-Expanders_Microchip-Tech_C47023.html).

Power the expander at **3.3 V**, with 100 nF bypass at its supply. Use 3.3 V I²C pull-ups, defined address pins (all low gives address 0x20), and a defined inactive reset level. Use the shared GP4/GP5 bus; start at 100 kHz for bring-up and move to 400 kHz once both devices are checked. Final pull-up values and matrix scan timing must be checked with the actual circuit.

Microchip specifies **GPA7 and GPB7 as output-only**; do not put matrix sense inputs on them. One usable assignment is nine inputs on GPA0–6 and GPB0–1, five row outputs on GPB2–6. Configure unused GPA7/GPB7 as outputs at a defined level. Preserve one diode per switch and high-impedance inactive rows; implement this by changing row directions, rather than driving inactive rows high. See [Microchip's input restriction](https://support.microchip.com/s/article/GPA7---GPB7-Cannot-Be-Used-as-Inputs-In-MCP23017).

## MCP23017-E/SO wiring to Pico 2

This pin map is for **MCP23017-E/SO, SOIC-28**, not MCP23S17 (SPI) or the QFN footprint. Check numbering in the EasyEDA symbol against the [current Microchip datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/DataSheets/MCP23017-MCP23S17-16-Bit-IO-Expander-with-Serial-Interface-DS20001952.pdf).

### Supply and configuration

| MCP pin | Name | Connection |
| --- | --- | --- |
| 9 | VDD | Pico 2 3V3 OUT, physical pin 36 |
| 10 | VSS | Common GND; e.g. Pico physical pin 38 |
| 18 | /RESET | 10 kΩ pull-up to 3.3 V |
| 15, 16, 17 | A0, A1, A2 | GND; selects 7-bit address 0x20 |
| 11, 14 | NC | Leave unconnected |
| 19, 20 | INTB, INTA | Leave unconnected; matrix is polled initially |

Fit **100 nF ceramic between pins 9 and 10**, physically beside the IC. Do not power this expander or its pull-ups from the LED 5 V rail. No level converter is needed on the 3.3 V bus.

### I²C bus

| MCP pin | Pico 2 GPIO | Pico physical pin |
| --- | --- | --- |
| 13, SDA | GP4 / I²C0 SDA | 6 |
| 12, SCL | GP5 / I²C0 SCL | 7 |

Use **4.7 kΩ from SDA to 3.3 V** and **4.7 kΩ from SCL to 3.3 V** as starting pull-ups for a short PCB bus. Check module pull-ups before fitting duplicates. This is the same Pico bus proposed for the display: connect its SDA/SCL in parallel, verify distinct addresses, and keep scan/display firmware nonblocking. The bus is separate from the Pi/audio board's own I²C wiring. Begin bring-up at 100 kHz; use 400 kHz after checking both devices and signal integrity.

### Matrix connections

Use the following mapping for five rows and nine columns. Panel nets are numbered **ROW1–ROW5** and **COL1–COL9**. The MCP signal names keep their manufacturer numbering (GPA0, GPB0, etc.). Firmware may use zero-based array indices independently of schematic labels.

| Matrix net | MCP signal | MCP physical pin |
| --- | --- | --- |
| ROW1 | GPB2 | 3 |
| ROW2 | GPB3 | 4 |
| ROW3 | GPB4 | 5 |
| ROW4 | GPB5 | 6 |
| ROW5 | GPB6 | 7 |
| COL1 | GPA0 | 21 |
| COL2 | GPA1 | 22 |
| COL3 | GPA2 | 23 |
| COL4 | GPA3 | 24 |
| COL5 | GPA4 | 25 |
| COL6 | GPA5 | 26 |
| COL7 | GPA6 | 27 |
| COL8 | GPB0 | 1 |
| COL9 | GPB1 | 2 |

The completed matrix wiring leaves GPA7 (28) and GPB7 (8) externally unconnected; configure them low until the power/audio additions are adopted. The current addition proposes GPA7 as POWER_ENABLE through an external switch driver. GPB7 stays externally unconnected and low; the former AUDIO_ENABLE relay assignment is retired. Codec mute is managed by the Pi through the Waveshare board, not this expander. See [power proposals](proposals.md#2-rear-rocker-and-shutdown) and [codec mute sequencing](../../../../hardware/audio.md#muting-and-power-sequencing). They must not be used as matrix inputs.

### Diode direction and scanning

**Confirmed matrix wiring:** column → switch → diode anode → diode cathode/bar → row. Use the active-low scanning plan below:

```text
COL input ── switch ── diode anode → cathode/bar ── ROW
```

The switch and diode can appear in the opposite order along the path; diode polarity is what matters. With that orientation:

1. Configure all nine columns as inputs with the MCP's internal pull-ups enabled. No individual column pull-up resistors are required for this initial internal-pull-up scheme. I²C pull-ups are separate and still required.
2. Set row output latch bits low before enabling a row output. Keep inactive rows as inputs/high-impedance with their pull-ups disabled.
3. Enable one row as a low output, allow signals to settle, and read all column inputs across both ports. Low means pressed for that row.
4. Return the row to high-impedance, then select the next row. Debounce complete scans in firmware.

Keep this diode direction consistent across all matrix-connected panel and encoder push switches. No diode reversal is needed for this plan.

Eight encoder push switches are in the matrix and use no extra expander wires. Encoder 9 push is connected directly as described below. Encoder A/B rotation contacts remain direct Pico inputs. During bring-up, verify address 0x20, then test one switch and simultaneous presses before enabling the complete UI.

## Encoder 9 push switch

Use the former spare **GP28, physical Pico pin 34**. Connect one push-switch contact to GP28 and the other to GND, with **10 kΩ from GP28 to 3.3 V**. This is a standalone active-low switch, not a matrix position: no matrix diode is needed. Do not connect this switch to any matrix row/column. Debounce it separately in firmware. Its rotation A/B pins remain GP22/GP26.

## Pi data connection

Recommended starting interface: **3.3 V UART**, with TX/RX crossed:

| Pi 4B physical header pin | Signal | Custom PCB connection |
| --- | --- | --- |
| 8 | GPIO14 / TXD | MCU UART RX |
| 10 | GPIO15 / RXD | MCU UART TX |
| 6 | GND | Common PCB ground |

No level shifter is needed between 3.3 V UART interfaces. The 5 V AHCT buffer is only for LED data; never route its output to Pi GPIO. Enable the UART and disable the Linux serial console on that port; account for Bluetooth/UART assignment when configuring it. See [Raspberry Pi UART documentation](https://www.raspberrypi.com/documentation/computers/configuration.html). Keep onboard MCU programming/debug access separate from the runtime UART link.

### Physical UART cable

Place **J_PI_UART**, a keyed three-pin **JST-XH-style 2.50 mm through-hole connector**, on the custom PCB. Use the footprint matching the actual chosen connector; JST-XH is not a 2.54 mm pin header. Suggested pinout:

| Custom connector pin | PCB connection | Pi 4B header destination |
| --- | --- | --- |
| 1 | GND | Physical pin 6, GND |
| 2 | PICO_TX: GP0, Pico physical pin 1 | Physical pin 10, GPIO15/RXD |
| 3 | PICO_RX: GP1, Pico physical pin 2 | Physical pin 8, GPIO14/TXD |

Use a short internal three-wire harness: mating crimp housing at the custom PCB, 2.54 mm female GPIO contacts at the Pi. Label GND/TX/RX from the Pico's perspective on the PCB. Check continuity end-to-end; do not assume cable colors or connector numbering perform the TX/RX crossover for you.

The DA7212 board also attaches to the Pi GPIO header. Plan a compatible stacking header or GPIO ribbon breakout exposing pins 6/8/10 while the audio board remains connected. Check actual header heights and pin use before fixing the enclosure. This connector carries **data and ground only**: neither 5 V nor 3.3 V power is included. Pi and custom PCB power paths remain in [power.md](power.md).

## Other constructions considered

- **Core2350B:** enough GPIO for direct wiring, but less convenient sourcing for this project.
- **ESP32 development board:** viable, but choose one exact board before budgeting usable GPIO; flash/boot pins and board layouts vary. Wireless connectivity is not required here. See [Espressif's DevKitC guide](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html).
- **74HC165/74HC595 shift registers:** common and available in hand-solderable packages, but scanning a 14-wire matrix needs multiple chips and more control wiring. A single MCP23017 is the simpler proposed first build.
- **Bare RP2040/RP2350:** not recommended for this hand-assembly preference; using a module avoids soldering their QFN packages and designing their minimum support circuit.

See [EasyEDA setup](../easyeda.md) for module and footprint placement.
