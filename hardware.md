# Hardware

**Architecture selection, 26 October 2026:** use **STM32H743IIT6 (audio/sequencer, LQFP176)** and **STM32G0B1RCT6 (panel, LQFP64)**, replacing Pi 4B + Pico 2. Include a **USB3300 High Speed ULPI PHY** for **16 mono USB recording channels**. Memory: **W9825G6KH-6I 32 MiB SDRAM + MX25L25645GMI-08G 32 MiB QSPI NOR**; see [memory](docs/hardware/memory.md). Daisy Seed and Teensy 4.1 are owned test platforms. See the [architecture decision and validation plan](docs/hardware/mcu-direction.md) and [package checks](docs/hardware/mcu-source-check.md).

One custom control PCB carries switches, encoders, RGB LEDs and the display connection; the codec, analogue circuitry and audio sockets share a separate audio I/O PCB. Both MCUs, external memory and USB PHY belong on the main/control PCB; keep the SDRAM bus local to H743. The enclosure and front panel are custom.

## Current design

| Area | Status |
| --- | --- |
| Controller | **STM32G0B1RCT6**, LQFP64, 256 KB flash / 144 KB RAM; **C3034735**, selected for panel margin and assembly stock |
| Panel | 35 tactile buttons, 9 encoders, 28 RGB indicators |
| LEDs | WS2812B-2020-V6; 5 V AHCT data buffer |
| Display | 2.42-inch SSD1309, 128×64, four-pin I²C, 3.3 V; module dimensions/color to confirm |
| Button scanning | Keep 5×9 diode matrix; direct G0B1 scanning selected; no MCP23017; exact pins pending |
| Audio | One 6.35 mm stereo headphone jack plus 6.35 mm LEFT/RIGHT line outputs; mono line input; separate audio I/O PCB; **TLV320AIC3204IRHBR (C24109)** ADC/DAC with separate integrated line/headphone drivers; same stereo mix, no cue; Daisy for first engine tests |
| External MIDI | TRS Type A IN/OUT; HCPL-0601 input and dedicated AHCT output buffer selected; circuit values pending |
| USB | 16 mono recording channels, intended 44.1 kHz/24-bit, plus MIDI; H743 + **USB3300 HS PHY** selected; **one USB-C power/data port**; 5 V / 3 A source baseline, rear red insufficient-power indicator |
| Audio/sequencer processor | **STM32H743IIT6**, LQFP176, selected for SDRAM/ULPI/storage pin margin |
| Memory | 2 MB internal firmware flash; **W9825G6KH-6I (C97572)** SDRAM + **MX25L25645GMI-08G (C526821)** NOR, 32 MiB each |
| Power | Single-port 5 V / 3 A input; TUSB320LAI + TPS259470A + AP63203 + TLV70433 baseline; provisional ~2.4 A input budget; passive values and hardware validation pending |

The MCU/USB PHY selection is settled. Capacity, timing and electrical operation still require validation; pin/clock allocation and analogue/power support values remain open; power IC baseline is documented. Selected parts do not imply a completed schematic or validated PCB.

## Confirmed refinements

- Use **SMD PCB assembly**. Hand-solderability is no longer a component selection constraint. LCSC supply and JLCPCB assembly inventory are checked separately; see the [dated sourcing check](docs/hardware/mcu-direction.md#assembly-and-sourcing-refinement--26-october-2026).

- Rear maintained rocker switch; G0B1 requests orderly audio/storage shutdown before switching the main rails off.
- One USB-C power/data port; insufficient sources may be refused with a rear red status LED.
- Separate single-gang 10 kΩ linear master-volume pot; all physical outputs follow software gain. Use the G0B1 internal ADC instead of ADS1115; verify noise/resolution on hardware. Use codec mute/sequencing; no external relay bank or separate headphone trim in the baseline.
- Battery provision is enclosure space for a complete power bank plugged into the shared USB-C port instead of the computer connection; no onboard charging or UPS.
- Mechanical parts and PCB construction are managed in the owner's EasyEDA project.

The topic documents below describe the selected MCU architecture. Previous Pi/Pico wiring and proposals are preserved in the [prototype archive](docs/archive/pi-prototype/README.md); use them only as historical references, never as STM32 pin maps.

## Documentation

- [MCU architecture review](docs/hardware/mcu-direction.md): recommendations, memory/I/O budgets, migration and acceptance experiment.
- [External memory](docs/hardware/memory.md): selected RAM/NOR, integration and sourcing.
- [MCU primary-source checks](docs/hardware/mcu-source-check.md): package-specific SDRAM, serial RAM and USB restrictions.
- [Proposals for review](docs/hardware/proposals.md): remaining decisions and suggested implementations.
- [Controller and GPIO](docs/hardware/controller.md): G0B1 responsibilities, direct scanning, pin budget, UART and debug access.
- [Switches, encoders, and panel](docs/hardware/controls.md): quantities, matrix, caps, and mechanical fit.
- [Display](docs/hardware/display.md): OLED wiring, connector, and software notes.
- [RGB LEDs and light guides](docs/hardware/leds.md): selected LED, circuit parts, brightness, and optics.
- [Power, battery, and shutdown](docs/hardware/power.md): selected power ICs, provisional load budget, rocker and remaining circuit calculations.
- [Audio](docs/hardware/audio.md): AIC3204, sockets, master volume, mute, layout and USB recording.
- [MIDI and USB connections](docs/hardware/io.md): external digital connections and supporting circuits.
- [EasyEDA workflow](docs/easyeda.md): component placement, LED schematic, layout, and bring-up.

## Before the first panel PCB

1. Prototype a few LEDs with the intended light-guide material and panel spacing.
2. Confirm switch/cap fit, encoder orientation, and display dimensions with physical samples.
3. Use the selected MCUs/PHY and memory capacities to finalize the simultaneous pin/clock map, memory interfaces, inter-MCU connection and power budget; benchmark the full workload before PCB manufacture.
4. Recheck assembly stock and match exact manufacturer order codes to footprints.
5. Verify the selected codec circuit, power input, and grounding/layout.
