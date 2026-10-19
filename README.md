# MD Controller

A compact, standalone electronic music hardware project inspired by the Elektron Machinedrum and similar instruments.

The plan is to run audio on a Raspberry Pi and use a separate microcontroller for the physical controls, RGB LEDs, and possibly the display. The controls will live on a custom PCB with a purpose-built enclosure and front panel.

## Planned hardware

- Raspberry Pi for audio and the main application; model and audio interface TBD.
- Microcontroller for scanning controls and driving feedback; Waveshare Core2350B or STM32 under consideration.
- 35 tactile buttons: 32 with round caps and 3 with rectangular caps.
- 9 rotary encoders.
- Yellow SSD1309 OLED, intended to use I²C.
- 28 RGB indicators, potentially using SMD LEDs beneath printed light guides.

This project is in the hardware exploration stage. Parts, mechanics, and the connection between the Pi and MCU are still being decided.

See [hardware.md](hardware.md) for component candidates, wiring notes, and the LED recommendation.
