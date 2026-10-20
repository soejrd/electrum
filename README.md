# MD Controller

A compact, standalone electronic music instrument inspired by the Elektron Machinedrum.

A Raspberry Pi 4 Model B runs audio and the main application. One custom control PCB carries a Pico 2, 35 tactile buttons, nine encoders, 28 RGB indicators, a small OLED, and supporting circuitry. The project includes a custom enclosure and front panel.

Planned connections include stereo headphones, a second stereo socket, left/right line outputs, a mono line input, TRS MIDI input/output, and future USB audio/MIDI. USB-C power and portable operation are being explored.

## Status

Hardware design and prototyping. The Pi 4B, Pico 2, RGB LED type, and Waveshare DA7212 audio board are selected; panel audio circuitry, power, and the final GPIO allocation are still being worked out.

## Documentation

- [Instrument requirements and interview notes](docs/instrument.md)
- [Signal path](docs/signal-path.md)
- [Software foundations and initial research](software.md)
- [Hardware overview and topic index](hardware.md)
- [EasyEDA schematic and PCB workflow](docs/easyeda.md)

## Reference manuals

- [Elektron Machinedrum SPS-1UW MKII manual](reference/ELEKTRON_SPS1UWMKII_ENG.pdf)
- [Elektron Digitone II manual](reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf)
