# Controller and GPIO

[Hardware overview](../../hardware.md) · 30 October 2026.

**Selected part: STM32G0B1RCT6 — C3034735**, LQFP64, 64 MHz, 256 KB flash / 144 KB RAM, SMD assembly. The panel MCU owns scanning, debounce, encoders, OLED rendering, LEDs and master-pot readings. **Daisy Seed Rev5 / STM32H750** owns musical state, sequencing, synthesis, effects, storage, onboard codec and computer USB. The [carrier plan](../../hardware.md) records the architecture; the rear switch directly cuts power to both MCUs.

## MCU support circuit

| G0B1 LQFP64 pad | Connection |
| --- | --- |
| 8 VDD/VDDA | 3V3_PANEL; 100 nF + 4.7 µF local bypass |
| 9 VSS/VSSA | Ground |
| 7 VREF+ | 3V3_PANEL; 100 nF + 1 µF; disable internal VREFBUF |
| 6 VBAT | 3V3_PANEL; 100 nF; no backup battery |
| 12 PF2/NRST | 10 kΩ to 3V3_PANEL, 100 nF to ground; reset test pad |
| 45 PA13 / 46 PA14 | SWDIO / SWCLK; accessible debug pads plus GND and target-voltage reference |

Use internal oscillator; no carrier crystal. Configure BOOT0/SWCLK option bytes to preserve debug recovery. Debug target voltage is a reference, not a supply input. Check symbol against [ST package pinout](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf).

Panel PA2 TX is open-drain with **4.7 kΩ to Seed digital 3.3 V, physical pin 38**; keep high-impedance until main power is valid. Seed TX to panel RX has no panel-side pull-up. This prevents panel pull-ups driving an unpowered Seed. Verify rise time at the selected baud rate.

## GPIO allocation

The draft [pin plan](pin-clock-plan.md) includes Seed header reservations; the [pad/AF CSV](pin-map.csv) contains G0B1 only. The table below is the signal budget; cross-check the allocation in CubeMX and the schematic before routing.

| Function | Signals |
| --- | ---: |
| Nine encoder A/B pairs | 18 |
| 5×9 button matrix | 14 |
| Encoder-9 push | 1 |
| SSD1309 I²C | 2 |
| Timer/DMA LED data | 1 |
| Seed UART TX/RX | 2 |
| Master pot ADC | 1 |
| SWD | 2 |
| Subtotal | **41** |

Direct cutoff is selected: no rocker GPIO, shutdown hold handshake or always-on standby role is required. PB12 enables the main eFuse after USB-C source acceptance; see [power](power.md). Reserve reset/boot and clock access separately. TRS MIDI belongs to Seed; panel USB is not a required second computer interface. Use the fixed 35-button requirement and matrix CSV; report artwork discrepancies without changing the panel.

## Matrix scanning

Keep the **5×9 diode matrix**: 35 buttons + eight encoder pushes occupy 43 of 45 positions. Encoder-9 push stays a separate active-low input. Scan directly from G0B1; **MCP23017 is removed**.

Preserve diode direction: column → switch → diode anode → cathode/bar → row. Columns are pulled-up inputs; pre-load row output low, enable one row, allow settling, read columns, then return it to high impedance. Inactive rows remain high impedance. Debounce completed scans and verify simultaneous held buttons.

Encoder A/B inputs use 3.3 V pull-ups and a quadrature state decoder; common goes to GND. See [controls](controls.md) for mechanical parts and contact wiring. Do not use a long button debounce lockout for encoder edges.

## Main-MCU link

Use a **3.3 V crossed UART**, TX→RX and common ground. Start at **230,400 baud, 8-N-1**; framing, CRC/versioning, event ordering, batching, reconnect and held-button release behavior remain protocol work. Qualify the open-drain TX rise time before increasing speed. Send logical control events toward Seed; return semantic display/LED state. G0B1 renders locally using the shared C renderer. Musical timing and lock resolution stay on Seed.

Seed USART1 uses D13/PB6 TX (physical 14) to G0 PA3 RX, and D14/PB7 RX (physical 15) from G0 PA2 TX. Use direct PCB traces on the carrier; no UART harness is required. Supply-domain and startup connections follow power-connections.md.

## Display, LEDs and volume

- [OLED](display.md): local 1 KB framebuffer; asynchronous transfers must not stall scanning.
- [LEDs](leds.md): timer/DMA waveform through the selected 5 V AHCT buffer; no RP2350 PIO dependency.
- [Master volume](audio.md#master-control-and-startup): internal ADC reads the filtered 10 kΩ pot; **ADS1115 is removed**.

## Programming and bring-up

### PCB probe points

The carrier exposes 19 `Test-Point-0.5mm` pads (0.5 mm round, hand-probe only). They are importable test fixtures, not fitted or assembled parts:

| Probe designator | Net | Purpose |
| --- | --- | --- |
| `SWDIO`, `SWCLK` | SWDIO, SWCLK_BOOT0 | G0 SWD data/clock |
| `NRST` | NRST | G0 reset |
| `3V3_P` | 3V3_PANEL | G0 debug/RD target-voltage reference (not a power feed) |
| `5V_M`, `VBUS`, `EFUSE_EN` | 5V_MAIN, VBUS_PORT, EFUSE_EN | main rail, raw port VBUS and eFuse-enable |
| `3V3_S` | 3V3_SEED | Seed rail sense |
| `LED_END` | 5V_MAIN | far end of the LED power chain |
| `TX`, `RX` | PANEL_MAIN_TX, PANEL_MAIN_RX | inter-MCU UART |
| `GND`, `GND1`–`GND7` | GND | ground reference beside the probes above |

Place each near its node with a local ground probe; the target-voltage reference is a sense pad, never a supply input. See the [placement guide](pcb-placement.md).

Provide SWD, GND, target-voltage reference and reset access for each MCU. The selected PCB USB-C/internal micro-USB connection preserves Seed ROM DFU. Panel updates through the inter-MCU link also require an implemented bootloader. Keep G0 SWD and Seed micro-USB/SWD recovery accessible.

First verify rails/reset/SWD, then one input, matrix combinations, encoders, OLED orientation and LED order. Finally measure input responsiveness with display/LED traffic and reconnect tests. No STM32 panel firmware or physical board is validated yet; the pin allocation has only passed static package/AF checks.
