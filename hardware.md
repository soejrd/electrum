# Hardware

One custom control PCB contains the Pico 2, tactile switches, encoders, RGB LEDs, supporting ICs, and display connection. It connects to a separate Raspberry Pi, which runs audio and the main application. The enclosure and front panel are custom.

The MCU scans controls and drives visual feedback. A 3.3 V UART connection to the Pi is proposed; the message protocol remains to be defined.

## Current design

| Area | Status |
| --- | --- |
| Controller | Pico 2 (RP2350), non-wireless, mounted on headers |
| Panel | 35 tactile buttons, 9 encoders, 28 RGB indicators |
| LEDs | WS2812B-2020-V6; 5 V AHCT data buffer |
| Display | 2.42-inch SSD1309, 128×64, four-pin I²C, 3.3 V; module dimensions/color to confirm |
| Button scanning | MCP23017 and 5×9 diode matrix proposed |
| Audio | Same mix on 3.5 mm headphones, 6.35 mm stereo, and 6.35 mm L/R; mono line input; Waveshare DA7212 Audio Board (A) selected; panel output circuit pending |
| External MIDI | TRS MIDI IN and OUT required; interface circuits pending |
| USB | Computer audio/MIDI required; separate POWER and COMPUTER USB-C ports proposed |
| Main Pi | Raspberry Pi 4 Model B selected |
| Power | USB-C PD brick or power bank proposed; final power path, battery arrangement, and shutdown circuit pending |

Recommendations and capacity budgets are provisional until bench-tested. Selected parts do not imply that a complete schematic or PCB has been validated.

## Confirmed refinements

- Rear maintained rocker switch.
- Separate master-volume potentiometer; all physical outputs follow it. Optional rear headphone trim remains undecided.
- Battery provision is enclosure space for a complete power bank plugged into the normal USB-C POWER input; no onboard charging or UPS.
- Mechanical parts and PCB construction are managed in the owner's EasyEDA project.

See [hardware proposals for review](docs/hardware/proposals.md) for suggested implementations, cooling, and OS. Proposals are not confirmed selections.

## Documentation

- [Proposals for review](docs/hardware/proposals.md): remaining decisions and suggested implementations.
- [Controller and GPIO](docs/hardware/controller.md): Pico 2, expander, pin budget, and Pi UART.
- [Switches, encoders, and panel](docs/hardware/controls.md): quantities, matrix, caps, and mechanical fit.
- [Display](docs/hardware/display.md): OLED wiring, connector, and software notes.
- [RGB LEDs and light guides](docs/hardware/leds.md): selected LED, circuit parts, brightness, and optics.
- [Power, battery, and shutdown](docs/hardware/power.md): USB-C PD proposal, distribution, and earlier Pi 3B baseline.
- [Audio interface](docs/hardware/audio.md): sockets, codec/module recommendation, output stages, input, and future USB tracks.
- [MIDI and USB connections](docs/hardware/io.md): external digital connections and supporting circuits.
- [EasyEDA workflow](docs/easyeda.md): component placement, LED schematic, layout, and bring-up.

## Before the first panel PCB

1. Prototype a few LEDs with the intended light-guide material and panel spacing.
2. Confirm switch/cap fit, encoder orientation, and display dimensions with physical samples.
3. Finalize the MCU pin map, Pi connection, and power budget.
4. Choose exact orderable LED and driver variants before assigning footprints.
5. Verify the DA7212 board, panel audio circuit, power input, and grounding/layout alongside the Pi hardware.
