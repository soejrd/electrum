# Hardware

Working design notes. Quantities describe the intended panel; recommendations are provisional until tested on the bench.

## Architecture

- **Raspberry Pi:** audio processing and the main application. Model, audio interface, and audio I/O are TBD.
- **MCU:** button scanning, encoder decoding, LED updates, and possibly display rendering.
- **Custom PCB:** controls, LEDs, power distribution, and connections to the Pi/MCU.
- **Pi ↔ MCU:** USB serial is a reasonable first prototype connection; the final transport and message protocol are TBD.

Keep scanning and visual feedback responsive independently of audio processing. Let the Pi send display/LED state and receive button/encoder events.

## MCU

**Starting recommendation: Waveshare Core2350B without external PSRAM.** STM32 remains an alternative if a specific part or existing firmware makes it more convenient.

RP2350 has 520 KB of internal SRAM. As a sizing example, a 128×64 monochrome framebuffer uses 1,024 bytes and 28 RGB values use 84 bytes; the planned controls do not by themselves justify PSRAM. Revisit 2 MB or 8 MB if the display or UI becomes substantially more demanding. These are engineering estimates, not measured firmware usage. See the [RP2350 specifications](https://www.raspberrypi.com/products/rp2350/) and [Core2350B options and pinout](https://www.waveshare.com/wiki/Core2350B0).

Provisional GPIO budget, using addressable LEDs and encoder push switches in the button matrix:

| Function | GPIO |
| --- | ---: |
| 5×9 button matrix | 14 |
| 9 encoder A/B pairs | 18 |
| RGB LED data | 1 |
| I²C display | 2 |
| Total before communication/debug/spares | 35 |

Check actual board pin availability and peripheral assignments before routing; PSRAM-equipped variants also reserve pins. Retain access to programming/debug and reset.

## Switches

- 32 tactile switches with approximately 8 mm round caps.
- 3 tactile switches with rectangular caps.
- Target switch body: 12×12 mm, through-hole.
- Target actuator: square stem compatible with the chosen caps.
- Target force: 160 gf.
- Height under consideration: 7.3 mm or 8.5 mm; confirm the manufacturer's dimension reference and the assembled cap height.

Candidate: [Multicomp Pro MCDTS2-4N at Farnell](https://nl.farnell.com/multicomp-pro/mcdts2-4n/switch-spst-0-05a-12vdc-tht/dp/9471634). The listing specifies 12×12 mm, through-hole, 160 gf, and a 7.3 mm actuator height, but describes a **round actuator**. Verify cap compatibility; it is not yet a confirmed square-stem choice.

### Matrix

Use a **5×9 diode matrix** with one diode per switch to support simultaneous presses without ghosting. A 1N4148/1N4148W is a candidate; choose the package for the assembly method.

The matrix holds 45 switches: 35 panel buttons plus 9 encoder push switches leaves one spare position. Keep encoder A/B contacts outside the button matrix. Scan one matrix line at a time, leave inactive driven lines high-impedance, and debounce in firmware. Set diode direction to match the chosen scan polarity.

### Caps and panel

Round caps: approximately 8 mm. Rectangular cap dimensions are TBD. Test switch, cap, PCB-to-panel spacing, and panel cutout together before committing to the PCB footprint or enclosure dimensions.

## Encoders

**9× Bourns PEC16-4020F-S0024.** According to the [Bourns PEC16 datasheet](https://www.bourns.com/docs/product-datasheets/pec16.pdf), this ordering code specifies 24 pulses per revolution, no detents, a 20 mm flatted shaft, a momentary push switch, and horizontal/rear-facing terminals. Check the mechanical drawing against the intended panel layout before choosing the footprint.

Use two MCU inputs per encoder for quadrature decoding, with pull-ups and suitable contact filtering/debounce. The push switches can join the button matrix.

## Display

**Yellow SSD1309 OLED, intended interface: I²C.** Exact module, dimensions, and resolution are TBD. Verify that the purchased module exposes I²C, supports 3.3 V logic, and has suitable pull-ups; the controller name alone does not define the module's wiring. MCU ownership is the current preference, subject to a UI prototype.

## LEDs

**28 RGB indicators.** Existing 3 mm LEDs are mechanical placeholders. The next decision is the LED package and control method, tested together with the panel optics.

<!-- LED recommendation to be completed after checking datasheets and sourcing. -->

## Before the first panel PCB

1. Prototype a few LEDs with the intended light-guide material and panel spacing.
2. Confirm switch/cap fit, encoder orientation, and display dimensions with physical samples.
3. Finalize the MCU pin map, Pi connection, and power budget.
4. Choose exact orderable LED and driver variants before assigning footprints.
5. Decide the audio interface, power input, and grounding/layout requirements alongside the Pi hardware.
