# MD Controller

A compact, standalone electronic music instrument inspired by the Elektron Machinedrum.

The selected hardware architecture uses an STM32H743IIT6 audio/sequencer MCU and an STM32G0B1RCT6 panel MCU, with Daisy Seed and Teensy 4.1 as owned test platforms. One custom control PCB carries 35 tactile buttons, nine encoders, 28 RGB indicators, a small OLED, and supporting circuitry. The project includes a custom enclosure and front panel.

Planned connections include one stereo headphone socket, left/right line outputs, a mono line input, TRS MIDI input/output, and future USB audio/MIDI. One shared USB-C power/data port targets a suitable 5 V / 3 A source; a powerbank supports standalone operation.

## Status

Hardware design and prototyping. The [26 October MCU decision](docs/hardware/mcu-direction.md) replaces Pi 4B/Pico 2 with H743IIT6 + G0B1RCT6, a USB3300 HS PHY and a 32 MiB SDRAM + 32 MiB NOR capacity baseline. USB recording targets 16 mono channels. The selected audio codec is TLV320AIC3204IRHBR (C24109). External memory parts are [selected](docs/hardware/memory.md); analogue support circuits, power passives and pin/clock allocation remain schematic work; full DSP/USB operation needs validation before PCB manufacture.

Software: a standalone SuperCollider plugin wraps eleven C drum voices at
44.1 kHz. A two-track sequencer, per-hit parameter locks, browser panel and shared
SOURCE renderer are implemented. Initial Pi 4 correctness and short live load
tests pass; sustained testing and real panel integration remain.
This remains the working desktop/Pi reference; the selected MCU runtime has not been implemented or benchmarked. C voice wrappers and the shared C display renderer provide reuse boundaries; the SuperCollider sequencer/application needs a firmware port.
See the [task board](TASKS.md) for ready work and dependencies, and the
[Pi bring-up report](firmware/results/pi-bringup/README.md) for measured results.

## Documentation

- [Task board: ready tasks, blockers and agent handoffs](TASKS.md)

- [Instrument requirements and interview notes](docs/instrument.md)
- [Signal path](docs/signal-path.md)
- [Software direction and research](software.md)
- [Component reuse map and source audit](docs/software-reuse.md)
- [Mac sequencer agent tasks](docs/mac-sequencer-task.md)
- [Controller simulator plan and first task](docs/controller-simulator-plan.md)
- [Hardware overview and topic index](hardware.md)
- [EasyEDA schematic and PCB workflow](docs/easyeda.md)
- [SuperCollider voice plugin](firmware/README.md)
- [Plugin integration notes](firmware/docs/integration.md)
- [Reference voice dependency audit](firmware/docs/dependency-audit.md)
- [Raspberry Pi measurement procedure](firmware/docs/pi-measurement.md)

## Reference manuals

- [Elektron Machinedrum SPS-1UW MKII manual](reference/ELEKTRON_SPS1UWMKII_ENG.pdf)
- [Elektron Digitone II manual](reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf)
