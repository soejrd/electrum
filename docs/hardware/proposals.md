# Remaining hardware decisions

[Hardware overview](../../hardware.md) · Updated 26 October 2026.

The main architecture is settled: **H743IIT6 + G0B1RCT6**, **AIC3204**, **USB3300**, one USB-C power/data port and the selected power ICs. Keep two PCBs: main/control and audio I/O. Both MCUs, memory and USB PHY belong on the main/control PCB; codec and analogue sockets stay together on the audio PCB.

## Selections completed in this pass

| Function | Selected part | Assembly part |
| --- | --- | --- |
| 32 MiB x16 SDRAM | Winbond **W9825G6KH-6I**, TSOP-II-54 | **C97572** |
| 32 MiB QSPI NOR | Macronix **MX25L25645GMI-08G**, SOP-16 | **C526821** |
| USB D+/D− ESD protection | STMicroelectronics **USBLC6-2SC6**, SOT-23-6 | **C7519** |
| MIDI IN optocoupler | Broadcom **HCPL-0601-500E**, SO-8 | **C45303** |
| LED data / MIDI OUT buffers | TI **SN74AHCT1G125DBVR**, SOT-23-5; two separate instances | **C7484** |
| Matrix diodes | ST (Semtech) **1N4148W**, SOD-123; 43 populated positions | **C81598** |

Memory integration and dated stock are in [memory](memory.md); interface requirements and sourcing are in [I/O](io.md), [LEDs](leds.md) and [controls](controls.md). These are selected parts, not completed circuits. No extra RAM supply, GPIO expander, external pot ADC, USB hub or independent cue bus is added.

## Work still required

| Order | Work | Deliverable |
| --- | --- | --- |
| 1 | Simultaneous H743/G0B1 pin and clock allocation | FMC, QSPI, SAI/I²C, ULPI, MIDI, panel UART, timer/DMA, ADC, CC/power controls and SWD without conflicts. Select exact clock parts and prove USB3300's 24 MHz and 44.1 kHz audio clock plan. |
| 2 | Complete support circuits | Power passive values/limits, codec levels/coupling/mute, compliant MIDI loop, USB CC/ESD/VBUS/shield and unpowered-domain behavior. See [power](power.md), [audio](audio.md), [I/O](io.md). |
| 3 | Mechanical and BOM reconciliation | Actual OLED dimensions/color, switch/cap and encoder fit, panel count/net discrepancies, exact connectors/rocker and assembly footprints. See [controls](controls.md), [display](display.md). |
| 4 | Review and bring-up | Schematic/ERC, PCB/routing review, memory integrity, measured power/noise, controls and sixteen-voice/USB workload tests before accepting the board. |

Shared-port firmware updates need a custom H743 USB/ULPI bootloader; ST's ROM USB DFU uses different pins. Provide SWD/reset recovery for both MCUs. This does not require another USB port.

Prior proposals are preserved in the [Pi prototype archive](../archive/pi-prototype/docs/hardware/proposals.md).
