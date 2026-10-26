# Controller and GPIO

[Hardware overview](../../hardware.md) · Selected 26 October 2026.

**STM32G0B1RCT6 — C3034735**, LQFP64, 64 MHz, 256 KB flash / 144 KB RAM, SMD assembly. The panel MCU owns scanning, debounce, encoders, OLED rendering, LEDs and master-pot readings. **STM32H743IIT6** owns musical state, sequencing, synthesis, effects, storage, codec and computer USB.

## GPIO allocation

This is a signal budget, **not a validated STM32 pin map**. Assign exact pins and alternate functions in the schematic before routing.

| Function | Signals |
| --- | ---: |
| Nine encoder A/B pairs | 18 |
| 5×9 button matrix | 14 |
| Encoder-9 push | 1 |
| SSD1309 I²C | 2 |
| Timer/DMA LED data | 1 |
| H743 UART TX/RX | 2 |
| Master pot ADC | 1 |
| SWD | 2 |
| Subtotal | **41** |

Additionally reserve one rear red power-status LED output, rocker input, main-switch enable, and the CC-controller status interface (I²C or GPIO, not assigned yet). G0B1 stays on the small standby rail; OLED/RGB remain off when the source is rejected. Reserve reset/boot and clock access separately. TRS MIDI belongs to H743; panel USB is not a required second computer interface. Confirm the matrix and encoder layout against actual PCB/artwork: existing notes say 35 buttons, while simulator artwork has a count discrepancy.

## Matrix scanning

Keep the **5×9 diode matrix**: 35 buttons + eight encoder pushes occupy 43 of 45 positions. Encoder-9 push stays a separate active-low input. Scan directly from G0B1; **MCP23017 is removed**.

Preserve diode direction: column → switch → diode anode → cathode/bar → row. Columns are pulled-up inputs; pre-load row output low, enable one row, allow settling, read columns, then return it to high impedance. Inactive rows remain high impedance. Debounce completed scans and verify simultaneous held buttons.

Encoder A/B inputs use 3.3 V pull-ups and a quadrature state decoder; common goes to GND. See [controls](controls.md) for mechanical parts and contact wiring. Do not use a long button debounce lockout for encoder edges.

## Main-MCU link

Use a **3.3 V crossed UART**, TX→RX and common ground. Baud rate, framing, CRC/versioning, event ordering, reconnect and held-button release behavior remain protocol work. Send logical control events toward H743; return semantic display/LED state. G0B1 renders locally using the shared C renderer. Musical timing and lock resolution stay on H743.

Connector type, pin order and any power contacts remain to choose; the old three-pin Pi harness is not a new STM32 wiring specification. Account for signals entering an unpowered board in the eventual power design.

## Display, LEDs and volume

- [OLED](display.md): local 1 KB framebuffer; asynchronous transfers must not stall scanning.
- [LEDs](leds.md): timer/DMA waveform through the selected 5 V AHCT buffer; no RP2350 PIO dependency.
- [Master volume](audio.md#master-volume-control): internal ADC reads the filtered 10 kΩ pot; **ADS1115 is removed**.

## Programming and bring-up

Provide SWD, GND, target-voltage reference and reset access for each MCU. The shared USB3300 port needs a custom H743 USB/ULPI bootloader; ST ROM USB DFU does not use that PHY. Panel updates through the inter-MCU link also require an implemented bootloader. SWD remains the initial programming/recovery path for both.

First verify rails/reset/SWD, then one input, matrix combinations, encoders, OLED orientation and LED order. Finally measure input responsiveness with display/LED traffic and reconnect tests. No STM32 panel firmware or physical pin mapping is validated yet.

[Previous Pico wiring snapshot](../archive/pi-prototype/docs/hardware/controller.md).
