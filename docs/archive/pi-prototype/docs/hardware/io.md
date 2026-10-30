> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../../hardware.md) and [current task board](../../../../../TASKS.md).

# Audio, MIDI, and USB

> **Architecture review — 26 October 2026:** the working direction is now an MCU-based instrument; see [MCU architecture review](../../../discrete-stm32/docs/hardware/mcu-direction.md). The Pi/Pico-specific wiring, selected boards and power/shutdown proposals below describe the previous prototype and require replacement before an MCU PCB is built. Physical panel and audio requirements remain unless explicitly revised.

[Hardware overview](../../../../../hardware.md)

## Selected computer interface — 26 October 2026

**STM32H743IIT6 USB HS controller + Microchip USB3300 ULPI PHY**, targeting sixteen mono capture channels at 44.1 kHz/24-bit plus MIDI. Physical outputs remain stereo. The panel uses STM32G0B1RCT6; the main computer audio connection belongs to H743. POWER and COMPUTER USB-C remain separate port proposals; CC, VBUS sensing/backfeed protection, ESD, PHY clock/reset/supply and differential routing are still schematic work. See the [MCU decision](../../../discrete-stm32/docs/hardware/mcu-direction.md#codec-usb-power-and-programming-consequences).

## Previous Pi prototype


Confirmed requirements: Raspberry Pi 4 Model B; one 6.35 mm stereo headphone jack and 6.35 mm left/right line outputs carrying the same stereo mix; one mono 6.35 mm line input; TRS MIDI input/output; future USB audio/MIDI; USB-C power; rear power control. See [audio interface](../../../../hardware/audio.md) for the module recommendation and analogue circuits.

**Pi 4 Model B is selected.** Its USB peripheral connection and external power path must be designed together. The [official Raspberry Pi OTG application note](https://pip-assets.raspberrypi.com/categories/685-app-notes-guides-whitepapers/documents/RP-009276-WP-1-Using%20OTG%20mode%20on%20Raspberry%20Pi%20SBCs) describes the platform's peripheral mode. The earlier Pi 3B baseline in [power.md](power.md) is historical.
Proposed external ports: **USB-C POWER** and **USB-C COMPUTER**. The former accepts a USB PD source; the latter carries the instrument's USB audio/MIDI data. A generic computer port is not guaranteed to power the whole instrument. Do not wire the two VBUS supplies together. Design a proper self-powered data connection including VBUS detection/isolation, CC termination, and ESD protection; do not assume a USB extension plus GPIO power is the finished circuit.

## Audio

See [audio interface](../../../../hardware/audio.md) for the physical sockets, codec recommendation, and future multitrack USB requirements.

## TRS MIDI and controller GPIO

Use the standardized **TRS MIDI Type A** wiring, with a proper MIDI electrical interface: isolated MIDI IN and a compliant current-loop MIDI OUT, not raw UART wires on TRS sockets. Keep the MIDI input's isolation intact, including the prescribed shield/ground treatment. See the [MIDI TRS specification announcement](https://midi.org/specification-for-trs-adapters-adopted-and-released) and [MIDI electrical specification](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf).

Reserve Pico UART1 on GP8/GP9 for TRS MIDI at 31,250 baud; UART0 on GP0/GP1 talks to the Pi. The OLED and MCP23017 share GP4/GP5 to accommodate both UARTs. Use scheduled/asynchronous display transfers between matrix scans. See the [current Pico GPIO allocation](controller.md#gpio-allocation). GP28 is now assigned to encoder 9 push; final power-control circuitry needs an expander assignment or revised GPIO scheme.
