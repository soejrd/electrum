# MD Controller

A compact, standalone electronic music instrument inspired by the Elektron Machinedrum.

A Raspberry Pi 4 Model B runs audio and the main application. One custom control PCB carries a Pico 2, 35 tactile buttons, nine encoders, 28 RGB indicators, a small OLED, and supporting circuitry. The project includes a custom enclosure and front panel.

Planned connections include stereo headphones, a second stereo socket, left/right line outputs, a mono line input, TRS MIDI input/output, and future USB audio/MIDI. USB-C power and portable operation are being explored.

## Status

Hardware design and prototyping. The Pi 4B, Pico 2, RGB LED type, and Waveshare DA7212 audio board are selected; panel audio circuitry, power, and the final GPIO allocation are still being worked out.

Software: the first audio layer exists as a standalone SuperCollider UGen plugin under
[`firmware/`](firmware/). It wraps ten of the supplied C drum voices without changing
their DSP, builds a `.scx` plugin plus two SuperCollider-free helper binaries, and
enforces 44.1 kHz. Twenty further voices remain outside the plugin inventory; their
`reference/out/` dependencies are present locally (not stubbed). Nothing has been measured on a Pi
yet. The wrapped-versus-native offline audio comparison now runs successfully. See the plugin
[README](firmware/README.md) and the [software direction](software.md#next-step).

## Documentation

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
