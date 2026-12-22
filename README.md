# Electrum

### DIY Drum Machine/Synth

> **Alpha, work in progress.** There is no 1.0 yet. Features, saved pattern formats and hardware files can still change or break.

<img width="1262" height="723" alt="Electrum" src="https://github.com/user-attachments/assets/29725624-38f0-41ca-8430-92627c354bc3" />

A standalone electronic music instrument inspired by the Elektron Machinedrum: sixteen internal tracks, a fixed control panel, stereo audio and USB/MIDI.

## Hardware

The carrier uses a header-mounted **Daisy Seed Rev5** for audio/sequencing and **STM32G0B1RCT6** for the panel. It is being drawn in **EasyEDA Pro**. Circuit connections and parts are documented; CAD review and board validation remain.

**Start with [hardware.md](hardware.md).** For schematic work, use the [execution plan](docs/hardware/schematic-plan.md) and [BOM](docs/hardware/bom.md).

## Firmware

The macOS emulator runs sixteen tracks with 30 MD drum machines, twelve M2K synth machines, a Bohm-style kick and sixteen TR-808 voices (8W8 by A Thousand Details) at 44.1 kHz, with SOURCE/TRIGGER two FILTER pages, AMP, track FX, two LFOs and a mixer, locks, machine selection and mute. Run `simulator/start.sh`; the active pattern supports desktop save/reload and working-state recovery. Seed and G0B1 execution remain unvalidated.

- [Firmware development](firmware/README.md): architecture, build and checks
- [Emulator controls](simulator/README.md)
- [Instrument requirements](firmware/requirements.md): intended behavior and audio routing

## Navigate

- [File map](FILEMAP.md): where information and code live
- [Agent guide](CLAUDE.md): how to work in this repository (firmware: [firmware/CLAUDE.md](firmware/CLAUDE.md))
- [Task board](TASKS.md): work and dependencies
- [Reference material](reference/): manuals and datasheets

## License

GPL-3.0, see [LICENSE](LICENSE): the firmware contains GPL-3.0 code from [MONO2K](firmware/vendor-src/mono2k/README.md) and [Hortator](firmware/vendor-src/hortator/README.md), and a modified version of the voice circuits of
8W8 by A Thousand Details - https://github.com/athousanddetails/schwung-8W8
(GPL-3.0 with [additional terms](firmware/vendor-src/8w8/NOTICE)). Files marked MIT, and DaisySP, keep their own MIT notice.
