> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../../hardware.md) and [current task board](../../../../../TASKS.md).

# Switches, encoders, and panel

[Hardware overview](../../../../../hardware.md)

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

The matrix holds 45 switches: 35 panel buttons plus 8 encoder push switches uses 43 positions, leaving two spare. The ninth encoder push switch is wired directly to Pico GP28 (physical pin 34). Keep encoder A/B contacts outside the button matrix. Scan one matrix line at a time, leave inactive driven lines high-impedance, and debounce in firmware. Set diode direction to match the chosen scan polarity.

See [MCP23017 wiring and scan polarity](controller.md#mcp23017-eso-wiring-to-pico-2) for the row/column pin assignment, Pico connection, and support components.

### Caps and panel

Round caps: approximately 8 mm. Rectangular cap dimensions are TBD. Test switch, cap, PCB-to-panel spacing, and panel cutout together before committing to the PCB footprint or enclosure dimensions.

## Encoders

**9× Bourns PEC16-4020F-S0024.** According to the [Bourns PEC16 datasheet](https://www.bourns.com/docs/product-datasheets/pec16.pdf), this ordering code specifies 24 pulses per revolution, no detents, a 20 mm flatted shaft, a momentary push switch, and horizontal/rear-facing terminals. Check the mechanical drawing against the intended panel layout before choosing the footprint.

Use two MCU inputs per encoder for quadrature decoding, with pull-ups and suitable contact filtering/debounce. The push switches can join the button matrix.

## Encoder rotation wiring

Encoder 1–8 push contacts are in the matrix. Encoder 9 push is standalone: one contact to GP28 (physical pin 34), the other to GND, with a 10 kΩ pull-up from GP28 to 3.3 V. The rotation contacts are separate **A, B, and C/common** terminals; use the [Bourns PEC16 drawing](https://www.bourns.com/docs/product-datasheets/pec16.pdf) to identify them. Do not assume that the middle physical leg is common or that EasyEDA's numeric pads use the same ordering as another encoder family.

For every encoder:

- C/common → GND.
- A → its assigned Pico input and one 10 kΩ resistor to 3.3 V.
- B → its assigned Pico input and another 10 kΩ resistor to 3.3 V.
- Push contacts → existing matrix for encoders 1–8; encoder 9 push → GP28/GND as described above. Do not ground a matrix-connected push contact separately.

```text
3.3 V ── 10 kΩ ──┬── encoder A
                  └── Pico input A
3.3 V ── 10 kΩ ──┬── encoder B
                  └── Pico input B
GND ───────────────── encoder C/common
```

Use 18× 10 kΩ, 0603 resistors for the nine encoders’ A/B inputs, plus one 10 kΩ resistor for encoder 9 push. These are signal pull-ups, not series resistors; they connect to the same 3.3 V rail, not 5 V. No matrix diodes are needed on A/B. Start without extra debounce capacitors and use a proper quadrature state decoder that rejects invalid transitions; do not apply a long button-style lockout after every edge. Verify fast turns and LED/display activity on the assembled panel. If rotation direction is reversed, swap A/B assignment in firmware.

| Encoder | A → Pico GPIO (physical pin) | B → Pico GPIO (physical pin) |
| --- | --- | --- |
| 1 | GP2 (4) | GP3 (5) |
| 2 | GP6 (9) | GP7 (10) |
| 3 | GP10 (14) | GP11 (15) |
| 4 | GP12 (16) | GP13 (17) |
| 5 | GP14 (19) | GP15 (20) |
| 6 | GP16 (21) | GP17 (22) |
| 7 | GP18 (24) | GP19 (25) |
| 8 | GP20 (26) | GP21 (27) |
| 9 | GP22 (29) | GP26 (31) |


[Full Pico GPIO allocation](controller.md#gpio-allocation).
