# Remaining hardware decisions

> **Superseded architecture — 30 October 2026.** The current baseline is **Seed Rev5 + G0B1**, removable Seed headers, retained sockets and USB-C. Stereo USB audio/MIDI is accepted; the sixteen-channel USB requirement is retired. Open decisions: actual Rev5 analogue levels/power path; headphone amplifier; USB interconnect and socket mechanics; persistent storage/firmware partition; 44.1 kHz qualification. The discrete H743/codec/PHY selections below are historical. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md) · Updated 26 October 2026.

The main architecture is settled: **H743IIT6 + G0B1RCT6**, **AIC3204**, **USB3300**, one USB-C power/data port and the selected power ICs. Keep two PCBs: main/control and audio I/O. Both MCUs, memory and USB PHY belong on the main/control PCB; codec and analogue sockets stay together on the audio PCB.

## Selections completed in this pass

| Function | Selected part | Assembly part |
| --- | --- | --- |
| 32 MiB x16 SDRAM | Winbond **W9825G6KH-6**, TSOP-II-54 | **C62246** |
| 32 MiB QSPI NOR | Macronix **MX25L25645GMI-08G**, SOP-16 | **C526821** |
| USB D+/D− ESD protection | STMicroelectronics **USBLC6-2SC6**, SOT-23-6 | **C7519** |
| MIDI IN optocoupler | Everlight **H11L1S(TA)**, SMD-6 | **C78589** |
| LED data buffer | TI **SN74AHCT1G125DBVR**, SOT-23-5 | **C7484** |
| MIDI OUT switch | AOS **AO3400A**, SOT-23, regulated 3.3 V loop | **C20917** |
| Matrix diodes | ST (Semtech) **1N4148W**, SOD-123; 43 populated positions | **C81598** |

Memory integration and dated stock are in [memory](memory.md); the [RAM cost review](ram-cost-review.md) selects the cheaper commercial grade without reducing capacity. Interface requirements and sourcing are in [I/O](io.md), [LEDs](../../../../hardware/leds.md) and [controls](../../../../hardware/controls.md). These selections have circuit baselines below; schematic entry and electrical closure remain. No extra RAM supply, GPIO expander, external pot ADC, USB hub or independent cue bus is added.

## Step 1 and 2: schematic baseline prepared

- **Pin/clock allocation:** [plan](pin-clock-plan.md) and [package-pad/AF CSV](pin-map.csv). Both MCUs fit simultaneously, with eight G0 GPIOs spare. Shared 24 MHz oscillator **OT322524MJBA4SL, C717686**; 480 MHz CPU, SDRAM up to 100 MHz and nominal 44.1 kHz audio. Static pin/AF and clock arithmetic checks pass; oscillator load/tolerance, CubeMX import and physical timing remain release checks.
- **Support circuits:** [power values and tolerances](power-circuit.md), [audio/MIDI wiring and levels](audio-io-circuit.md), [MCU/memory/USB support](digital-support.md). Starting values, mute/shutdown sequence and main-off signal states are recorded. LED ceiling is **1.00 A**; provisional USB allocation is **2.29 A**. This is a paper design, not an entered/validated schematic.

## Work still required

| Work | Deliverable |
| --- | --- |
| Schematic entry and electrical closure | Draw the allocated nets/circuits; resolve oscillator supply/load confirmation, analogue connector ESD parts, exact passive/inductor packages, ADC off-state behavior and inter-board connector. Check every power/ground/exposed pad and footprint. |
| Mechanical and BOM reconciliation | Actual OLED dimensions/color, switch/cap and encoder fit, panel count/net discrepancies, exact connectors/rocker, current assembly stock and temperature limits. See [controls](../../../../hardware/controls.md), [display](../../../../hardware/display.md). |
| Review and bring-up | ERC, independent schematic/PCB review, clock/rail measurements, memory integrity, power/ESD/noise, controls and sixteen-voice/USB workload tests. |

Shared-port firmware updates need a custom H743 USB/ULPI bootloader; ST's ROM USB DFU uses different pins. Provide SWD/reset recovery for both MCUs. This does not require another USB port.

Prior proposals are preserved in the [Pi prototype archive](../../../pi-prototype/docs/hardware/proposals.md).
