# MD Controller

A standalone electronic music instrument inspired by the Elektron Machinedrum: sixteen internal tracks, a fixed control panel, stereo audio and USB/MIDI.

## Hardware

The carrier uses a header-mounted **Daisy Seed Rev5** for audio/sequencing and **STM32G0B1RCT6** for the panel. It is being drawn in **EasyEDA Pro**. Circuit connections and parts are documented; CAD review and board validation remain.

**Start with [hardware.md](hardware.md).** For schematic work, use the [execution plan](docs/hardware/schematic-plan.md) and [BOM](docs/hardware/bom.md).

## Software

The working desktop/Pi reference has eleven C drum voices wrapped in a SuperCollider plugin, a two-track sequencer, parameter locks, browser panel and shared C display renderer. A first SuperCollider-free offline core renders EFM-BD at 44.1 kHz; see the [M01 workflow](firmware/README.md#portable-core-m01). Initial Pi tests pass; the Seed runtime and sustained complete-instrument performance remain unvalidated.

- [Software direction](software.md) and [reuse map](docs/software-reuse.md)
- [Firmware/plugin workflow](firmware/README.md)
- [Simulator](simulator/README.md)

## Navigate

- [File map](FILEMAP.md): where information and code live
- [Agent guide](AGENTS.md): how to work in this repository
- [Task board](TASKS.md): work and dependencies
- [Instrument requirements](docs/instrument.md): intended behavior
- [Reference material](reference/): manuals, artwork and datasheets
