# Controller and GPIO

[Hardware overview](../../hardware.md) · 30 October 2026.

**Selected part: STM32G0B1RCT6 — C3034735**, LQFP64, 64 MHz, 256 KB flash / 144 KB RAM, SMD assembly. The panel MCU owns scanning, debounce, encoders, OLED rendering, LEDs and master-pot readings. **Daisy Seed Rev5 / STM32H750** owns musical state, sequencing, synthesis, effects, storage, onboard codec and computer USB. The [carrier plan](../../hardware.md) records the architecture; the G0 remains powered from 3V3_PANEL while USB is attached and controls Seed/main power through the eFuse.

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

Software standby is selected: PB12 disables the main eFuse while G0 retains panel power and services the existing encoder push inputs. Shutdown coordination uses the existing panel UART; no additional GPIO or schematic parts are required. Follow the [power sequence](power.md#software-standby-and-wake), including source acceptance before wake. Reserve reset/boot and clock access separately. TRS MIDI belongs to Seed; panel USB is not a required second computer interface. Use the fixed 36-button requirement and matrix CSV; report artwork discrepancies without changing the panel.

PCB service indicators reserve **PB14 (pad 34) for PANEL_RUN** and **PB15 (pad 35) for SEED_LINK**, in addition to the existing PB13 POWER_RED. Exact resistor wiring, reset states and heartbeat semantics are owned by [LED circuits](leds.md#internal-pcb-status-indicators--14-november-2026). These 14 November additions are documented allocations pending CAD entry and firmware implementation.

## Matrix scanning

Keep the **5×9 diode matrix**: 36 buttons + eight encoder pushes occupy 44 of 45 positions. Encoder-9 push stays a separate active-low input. Scan directly from G0B1; **MCP23017 is removed**.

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

The carrier exposes 19 probe pads — 18 `Test-Point-0.5mm` fixtures plus `5V_M`, now a through-hole `TESTPOINT-TH_BD1.8-D0.5_PD-1` — and six standalone `GND` copper pads. On 9 November 2026 the owner reported enlarging every probe pad to **1 mm** and added the six GND pads. Native CAD readback on 12 November confirms the 18 SMD pads at **1.00076 mm**, but `5V_M` reads **1.39954 mm copper / 0.70002 mm exported drill (the initial 0.07 mm API conversion was incorrect)**; fabrication confirmation remains open. The owner instructed no correction. See the [task-6 probe finding](tasks/pcb/06-check-release.md#probe-dimensions--confirmed-discrepancy). They are importable test fixtures, not fitted or assembled parts:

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

### Recovery-access additions — documented 9 November 2026

Owner request before fabrication: confirm which points can be soldered to or used to upload firmware if the build misbehaves. **Owner decision: record the list only; no schematic or PCB change in this revision.**

**Update, 9 November 2026:** on PCB1 the owner enlarged every probe pad to 1 mm, replaced `5V_M` with a through-hole test point and added six standalone `GND` pads — verified in the saved board. The signal additions in the table below (`PWR_IN`, the SWD header, the BOOT0 strap, `NRST`/`GND` pads and Seed SWD) are **not** present; the schematic was not changed, so a later revision would still need those nets added if they are wanted.

Already exposed by the 19 probe pads above: `SWDIO`, `SWCLK_BOOT0`, `NRST`, `3V3_PANEL`, `GND`/`GND1`–`GND7`, `PANEL_MAIN_TX`/`PANEL_MAIN_RX` (as `TX`/`RX`), `EFUSE_EN`, `VBUS_PORT`, `5V_MAIN`, `3V3_SEED`, and the LED-chain end on `5V_MAIN`. Seed ROM DFU uses the `J2` micro-USB pigtail, so the module's BOOT/RESET contacts, socket removal and cable bend must stay reachable.

Recommended additions if that access proves insufficient. Each is a schematic/PCB change and would need a task-5 re-import and routing:

| Net / item | Why |
| --- | --- |
| `PWR_IN` probe pad | Pre-eFuse node, directly connected to VBUS_PORT after SW29 removal; both probes measure the same input supply. No switch-drop measurement remains. |
| Solderable SWD header on `SWDIO`, `SWCLK_BOOT0`, `NRST`, `GND`, `3V3_PANEL` | The 0.5 mm pads are hand-probe only; a 1.27 mm or 2.54 mm footprint gives a real ST-Link connection with a local ground. |
| BOOT0 strap on `PA14` (`SWCLK_BOOT0`): 10 kΩ pull-down plus a pad or jumper to `3V3_PANEL` | BOOT0 currently relies only on the option bytes; a strap makes ROM-bootloader entry deliberate. |
| `NRST` to `GND` pad pair or button | Reset without a probe. |
| Seed SWD pads (optional) | ST-Link recovery on the H750 in addition to its micro-USB DFU. |

Do not add further `3V3_PANEL`/`3V3_SEED` drive points: both rails are regulator outputs. Inject at `PWR_IN` or `5V_MAIN` and keep the 3.3 V pads sense-only. ST AN2606 Rev 71 (table 112, pattern 11) confirms that the G0B1 ROM bootloader listens on USART2 PA2/PA3 (`PANEL_MAIN_TX`/`PANEL_MAIN_RX`) and starts by itself when flash is blank, so the Seed can load the G0 through J1; see the [Seed flasher](../../firmware/seed/g0-flasher/README.md). USB DFU on the G0 is unavailable: PA11/PA12 are encoder inputs. Loading and reloading this way worked on the board on 12 December 2026.
