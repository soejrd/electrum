# Switches, encoders, and panel

[Hardware overview](../../hardware.md)

## Switches

- 33 tactile switches with approximately 8 mm round caps.
- 3 tactile switches with rectangular caps.
- Target switch body: 12×12 mm, through-hole.
- Target actuator: square stem compatible with the chosen caps.
- Target force: 160 gf.
- Height under consideration: 7.3 mm or 8.5 mm; confirm the manufacturer's dimension reference and the assembled cap height.

Candidate: [Multicomp Pro MCDTS2-4N at Farnell](https://nl.farnell.com/multicomp-pro/mcdts2-4n/switch-spst-0-05a-12vdc-tht/dp/9471634). The listing specifies 12×12 mm, through-hole, 160 gf, and a 7.3 mm actuator height, but describes a **round actuator**. Verify cap compatibility; it is not yet a confirmed square-stem choice.

### Matrix

Use a **5×9 diode matrix** with one diode per switch to support simultaneous presses without ghosting. Select **ST (Semtech) 1N4148W, C81598, SOD-123**: 44 populated matrix positions. [JLCPCB](https://jlcpcb.com/partdetail/C81598) showed SMT assembly, Economic and Standard, with 4,057,297 stock / 3,666,495 available order quantity on 26 October 2026; recheck at ordering. This manufacturer is distinct from STMicroelectronics.

The matrix holds 45 switches: 36 panel buttons plus 8 encoder push switches uses 44 positions, leaving one spare. The ninth encoder push switch is wired directly to a dedicated G0B1 input; G0 PC8. Keep encoder A/B contacts outside the button matrix. Scan one matrix line at a time, leave inactive driven lines high-impedance, and debounce in firmware. Diode anode faces the pulled-up column; cathode faces the row driven low.

**Fabricated board:** a press test of all 36 buttons on 12 December 2026 matched the [optimised assignment](routing-optimization.md#assignment-to-implement), not the original CSV below. Use the optimised one in firmware. Encoder pushes are untested.

The [matrix connection CSV](matrix-map.csv) assigns all 45 intersections: 36 buttons, eight encoder pushes and one unpopulated position. BUTTON_01–36 are stable electrical IDs; map musical labels in firmware without changing panel positions. Fit one 10 kΩ pull-up to 3V3_PANEL on each of the nine column inputs. Each occupied position connects column → switch → diode anode → diode cathode/bar → row. Encoder 9 push remains direct on PC8.

The fixed panel's six-button navigation array holds **yes / no / up / down / left / right**. Five switches (SW32–SW36) were populated and the sixth was missing from every saved revision; [A1](../tasks/completed/A1.md) had already flagged the resulting 36-switch ambiguity. Owner decision, 9 November 2026: restore it as **SW37** (B3F-4055) with matrix diode **D41** (1N4148W) on row 5 / column 9 = **BUTTON_36**. `SW53`, the extra 36th switch in the 31 October A1 netlist, was also on `MATRIX_COL9`, so this reconstructs that position. Applied 9 November 2026 to **Schematic1** (`cf41a4c7d7486dde`): pre-edit checkpoint `8o3tviuq5zgicqs3`, apply operation `mutation:448637e4` (reported complete, document saved). The same edit was first applied by mistake to `Schematic1_1` and has been reverted there. Read-back, the exported Protel2 netlist and native DRC all confirm `SW37.4 → MATRIX_COL9`, `SW37.2 → $1N242 → D41.2`, `D41.1 → MATRIX_ROW5` (279 components, no duplicate designators; 0 DRC errors, 6 unattributed grouped warnings). The linked PCB has not been re-imported, so it still lacks SW37/D41.

See [direct MCU scanning](controller.md#matrix-scanning) for scan polarity. The [pin/clock plan](pin-clock-plan.md) assigns G0B1 row/column pins; verify those nets in the schematic. No expander is used.

### Caps and panel

Round caps: approximately 8 mm. Rectangular cap dimensions are TBD. Test switch, cap, PCB-to-panel spacing, and panel cutout together before committing to the PCB footprint or enclosure dimensions.

## Encoders

**9× Bourns PEC16-4020F-S0024.** According to the [Bourns PEC16 datasheet](https://www.bourns.com/docs/product-datasheets/pec16.pdf), this ordering code specifies 24 pulses per revolution, no detents, a 20 mm flatted shaft, a momentary push switch, and horizontal/rear-facing terminals. Check the mechanical drawing against the intended panel layout before choosing the footprint.

Use two MCU inputs per encoder for quadrature decoding, with pull-ups and suitable contact filtering/debounce. The push switches can join the button matrix.

## Encoder rotation wiring

Encoder 1–8 push contacts are in the matrix. Encoder 9 push is standalone: one contact to the dedicated G0B1 input, the other to GND, with a 10 kΩ pull-up from that input to 3.3 V. The rotation contacts are separate **A, B, and C/common** terminals; use the [Bourns PEC16 drawing](https://www.bourns.com/docs/product-datasheets/pec16.pdf) to identify them. Do not assume that the middle physical leg is common or that EasyEDA's numeric pads use the same ordering as another encoder family.

For every encoder:

- C/common → GND.
- A → its assigned G0B1 input and one 10 kΩ resistor to 3.3 V.
- B → its assigned G0B1 input and another 10 kΩ resistor to 3.3 V.
- Push contacts → existing matrix for encoders 1–8; encoder 9 push → dedicated G0B1 input/GND as described above. Do not ground a matrix-connected push contact separately.

```text
3.3 V ── 10 kΩ ──┬── encoder A
                  └── G0B1 input A
3.3 V ── 10 kΩ ──┬── encoder B
                  └── G0B1 input B
GND ───────────────── encoder C/common
```

Use 18× 10 kΩ, 0603 resistors for the nine encoders’ A/B inputs, plus one 10 kΩ resistor for encoder 9 push. These are signal pull-ups, not series resistors; they connect to the same 3.3 V rail, not 5 V. No matrix diodes are needed on A/B. Start without extra debounce capacitors and use a proper quadrature state decoder that rejects invalid transitions; do not apply a long button-style lockout after every edge. Verify fast turns and LED/display activity on the assembled panel. If rotation direction is reversed, swap A/B assignment in firmware.

Use logical encoder IDs 1–9 until the complete STM32 pin map is validated. [Controller signal budget](controller.md#gpio-allocation).
