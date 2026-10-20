# Audio, MIDI, and USB

[Hardware overview](../../hardware.md)

Confirmed requirements: Raspberry Pi 4 Model B; 3.5 mm headphones, 6.35 mm stereo, and 6.35 mm left/right line outputs carrying the same stereo mix; one mono 6.35 mm line input; TRS MIDI input/output; future USB audio/MIDI; USB-C power; rear power control. See [audio interface](audio.md) for the module recommendation and analogue circuits.

**Pi 4 Model B is selected.** Its USB peripheral connection and external power path must be designed together. The [official Raspberry Pi OTG application note](https://pip-assets.raspberrypi.com/categories/685-app-notes-guides-whitepapers/documents/RP-009276-WP-1-Using%20OTG%20mode%20on%20Raspberry%20Pi%20SBCs) describes the platform's peripheral mode. The earlier Pi 3B baseline in [power.md](power.md) is historical.
Proposed external ports: **USB-C POWER** and **USB-C COMPUTER**. The former accepts a USB PD source; the latter carries the instrument's USB audio/MIDI data. A generic computer port is not guaranteed to power the whole instrument. Do not wire the two VBUS supplies together. Design a proper self-powered data connection including VBUS detection/isolation, CC termination, and ESD protection; do not assume a USB extension plus GPIO power is the finished circuit.

## Audio

See [audio interface](audio.md) for the physical sockets, codec recommendation, and future multitrack USB requirements.

## TRS MIDI and controller GPIO

Use the standardized **TRS MIDI Type A** wiring, with a proper MIDI electrical interface: isolated MIDI IN and a compliant current-loop MIDI OUT, not raw UART wires on TRS sockets. Keep the MIDI input's isolation intact, including the prescribed shield/ground treatment. See the [MIDI TRS specification announcement](https://midi.org/specification-for-trs-adapters-adopted-and-released) and [MIDI electrical specification](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf).

Reserve Pico UART1 on GP8/GP9 for TRS MIDI at 31,250 baud; UART0 on GP0/GP1 talks to the Pi. The OLED and MCP23017 share GP4/GP5 to accommodate both UARTs. Use scheduled/asynchronous display transfers between matrix scans. See the [current Pico GPIO allocation](controller.md#gpio-allocation). GP28 is now assigned to encoder 9 push; final power-control circuitry needs an expander assignment or revised GPIO scheme.
