# EasyEDA Pro schematic plan

30 October 2026 · [Circuit index](../../hardware.md) · [Parts list](bom.md)

## Objective

Complete the existing **EasyEDA Pro carrier schematic**, ready to transfer to its linked PCB. Place every required component, wire every net, assign footprints and verify the exported connectivity. Preserve the fixed panel and work already in the project.

This plan covers schematic work. PCB routing, assembly ordering and firmware implementation are separate tasks. A clean schematic does not establish measured hardware performance.

## Design baseline

- Seed Rev5 on two removable 1×20 sockets; no duplicated MCU, codec, RAM or flash circuitry.
- STM32G0B1RCT6 panel MCU; 35 buttons, nine encoders, 28 RGB LEDs, OLED and 9 mm single-gang B10K pot.
- One PCB-mounted USB-C port; short internal micro-USB pigtail to Seed. Pigtail VBUS=5V_MAIN; Seed VIN pin 39=NC; Seed header USB pins 36/37=NC.
- 5 V / 3 A source policy, rear switch directly cuts instrument power; no standby or managed shutdown.
- PAM8908 headphones; mono input, L/R line outputs and TRS Type A MIDI IN/OUT.
- Use the existing carrier PCB arrangement. Do not add a separate jack board or change panel geometry without a concrete layout need.

Circuit values and connections come from the linked topic documents. Check library symbols against manufacturer pin tables; documentation is a design baseline, not proof a library symbol is correct. Record any conflict before copying the affected circuit.

## 1. Establish the project and shared nets

1. Open the owner's existing Pro project. Inventory existing sheets, placed parts, linked PCB, library symbols and current designators; preserve valid work.
2. Save an identifiable checkpoint before bulk edits. Work in this project, not a disconnected replacement.
3. Use these exact cross-sheet supply names: `VBUS_PORT`, `PWR_IN`, `5V_MAIN`, `3V3_PANEL`, `3V3_SEED`, `GND`. Seed AGND and DGND connect to the common ground plane; do not create an accidentally isolated audio ground.
4. Use functional signal names from [pin-map.csv](pin-map.csv). State signal direction at sheet boundaries. Use Pro's actual inter-sheet connectivity mechanism and verify it in the exported netlist; matching visible text alone is insufficient.
5. Keep existing unique designators. For newly separated work, reserve ranges below; never renumber another agent's sheet during parallel work.

## 2. Draw by sheet

Equivalent existing sheet divisions are fine; do not reorganize completed work just to match names.

| Order / sheet | New designator range | Place and wire | Source |
| --- | --- | --- | --- |
| 01 USB_POWER | 100–199 | USB-C, ESD/TVS, rear switch, CC controller, LDO, eFuse, voltage dividers, status LED, shield network and pigtail termination | [Power](power.md), [power pins](power-connections.md), [USB](io.md) |
| 02 SEED | 200–299 | Two socket strips with physical pins 1–40, labelled module functions, UART/MIDI/audio links, sense/pull-up rail, recovery access and explicit unused pins | [Pin plan](pin-clock-plan.md), [Rev5 reference](../../reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf) |
| 03 PANEL_MCU | 300–399 | G0 supply/reference/reset/debug, crossed UART and its pull-up, CC/control/sense GPIO connections | [Controller](controller.md), [package-pad map](pin-map.csv), [power pins](power-connections.md) |
| 04 CONTROLS | 400–599 | 35 button switches, 43 matrix diodes, nine encoders, direct ninth push input, column/encoder pull-ups and pot ADC circuit | [Controls](controls.md), [matrix map](matrix-map.csv), [pot](audio.md#master-control-and-startup) |
| 05 DISPLAY_LEDS | 600–699 | OLED connector and optional pull-ups, 28-LED chain, AHCT buffer, data resistor, bypass and bulk | [Display](display.md), [LEDs](leds.md) |
| 06 AUDIO | 700–799 | Line sockets/input divider, unused right input termination, headphone amp, pump/input/bypass capacitors, enable and five ESD devices | [Audio](audio.md) |
| 07 MIDI | 800–899 | Two TRS sockets, isolated receiver, MOSFET transmitter, resistors, diode and bypass | [MIDI](io.md#trs-midi-circuit) |

A component appears on **one sheet only**. For example: power sheet owns the status LED and sensing dividers; controls owns the pot/filter; audio owns the headphone EN resistor/pull-down; panel sheet connects those nets. A module's two socket strips are the Seed interface, not extra independent power inputs.

## 3. Component and wiring rules

- Enter value, tolerance/rating where relevant, manufacturer part and known C-code from [bom.md](bom.md). Do not substitute different IC variants solely because the symbol name is similar.
- Generic jacks, switch, pot and connectors need no sourcing search. Label contacts by function while drawing; verify actual contact-to-pad mapping before selecting a production footprint. Mark unverified mechanical footprints visibly as provisional.
- Check symbol pin numbers, hidden power pins, exposed pads, package orientation and footprint pad numbers against the exact datasheet. Match Seed socket numbering to the actual module, not a generic header's visual orientation.
- Use wires for local connections, named ports for cross-sheet nets, visible junction dots and explicit NC flags. Avoid ambiguous four-way wire crossings and long page-spanning wires.
- Show decoupling beside the relevant IC pins and label its supply. Keep charge-pump capacitors and headphone return intent visible. Document short-loop placement requirements on the sheet.
- Matrix IDs are electrical IDs; do not rearrange the fixed panel to match schematic row order. Encoder A/B are separate from their push contacts.
- DNP parts retain footprints and a DNP attribute; exclude them from fitted quantities. Test pads and mechanical items must not be mistaken for purchased ICs.

## 4. Check each sheet before integration

The sheet owner records these results in `schematic-checks.md` beside this plan, including project/checkpoint identity and date. Report pass, issue or provisional; never report an unperformed check as passed.

| Check | Required evidence |
| --- | --- |
| Parts | Reconcile populated quantities against the corresponding BOM block; record intentional differences |
| Pins | Exact symbol/footprint/datasheet match, including supply/ground/NC pads |
| Nets | Inspect exported connectivity for each IC and connector pin, not only the drawing |
| Ratings | Resistor power, capacitor voltage/effective capacitance, switch/contact current and polarity |
| Rails | Every component/pull-up on the intended rail; no unintended supply joins |
| ERC | Run available electrical/connectivity checks; resolve causes rather than broadly suppress warnings |

## 5. Integrate and audit the complete schematic

One integration owner checks all sheets together after individual work is saved.

### Power and USB

- Trace connector VBUS → switch → PWR_IN; LDO feeds panel; eFuse feeds 5V_MAIN. No wire bypasses switch/eFuse to the pigtail.
- Verify 3V3_PANEL and 3V3_SEED are separate, Seed VIN is NC and USB header D+/D− are NC.
- Verify USB-C duplicate USB2 contacts are joined correctly; CC pins remain separate; SBU unused. No extra Rd pair alongside the CC controller.
- Check eFuse variant/pinout, default-off EN, fault pull-up, OVLO divider direction, ILM and ramp capacitor.
- Check both ADC dividers and the firmware scaling notes. Check current-limit tolerance against the budget; do not treat allocations as measured maxima.
- Check cold attachment with main off, source refusal, panel reset, service programming and switch-off signal paths. Identify possible injection/back-power routes through UART, LED buffer, gain/enable pins and ESD rail connections. Resolve datasheet violations; retain physical transient checks for bring-up.

### Audio and MIDI

- Trace Seed OUT L/R to the correct line sockets and PAM inputs; headphones tip=L, ring=R, sleeve=GND.
- Check pump reservoir/flying-cap connections, amp gain straps to its own supply, and default-off EN. Do not duplicate Seed coupling/output resistors.
- Check line-input divider and right-input termination against Rev5, not later Seed revisions.
- Verify MIDI Type A tip/ring polarity and optocoupler/diode polarity. MIDI IN sleeve/body has no DC board-ground path.
- Check MIDI OUT resistor ratings, MOSFET G/S/D and the required UART TX inversion note.

### Controls and module interfaces

- Compare all G0 package pads to pin-map.csv and check simultaneous alternate-function/remap constraints; preserve SWD and reset.
- Count 35 panel buttons + eight matrix encoder pushes =43 occupied matrix positions; ninth push is PC8. Verify every diode direction and each column pull-up.
- Count 18 encoder rotation inputs and 28 chained RGB LEDs. Last LED DOUT is NC. Buffer /OE and pull-down are intentional.
- Verify OLED physical pin order, 3.3 V supply and optional pull-up population. Check pot endpoints/wiper and its ADC RC filter.
- Check Seed socket orientation, row spacing and recovery/pigtail clearance against actual module/mechanical references.

### Final consistency

- Run project-wide ERC, duplicate-designator checks, unconnected-pin checks and footprint-assignment checks. Every remaining warning needs a specific reason and disposition.
- Compare exported netlist to the pin/matrix maps and inspect cross-sheet nets for spelling errors or orphaned ports.
- Export BOM and reconcile quantities against bom.md. Update documentation for deliberate changes so CAD and docs agree.

## 6. Deliverables and completion criteria

Deliver together:

1. Saved editable EasyEDA Pro project and identifiable revision/checkpoint.
2. PDF of all schematic sheets.
3. Exported connectivity/netlist and BOM with reference designators, values, footprints, DNP state and available procurement identifiers.
4. `schematic-checks.md`: completed checks, evidence, resolved issues and remaining provisional mechanical/library items.

**Schematic complete:** all intended circuits connected, pin/net/BOM review done, no unexplained ERC findings. Provisional generic footprints may remain clearly listed while actual parts are obtained; they block final PCB footprint approval, not electrical drawing.

**Ready for PCB layout:** footprint pad mapping, connector/module dimensions and fixed-panel placement are confirmed; transfer/update the existing linked PCB and compare its netlist. PCB layout/DRC and board bring-up remain subsequent work.

## Agent handoff

Copy this task to the coordinating agent:

> Complete the existing EasyEDA Pro schematic using docs/hardware/schematic-plan.md. Start by inspecting the existing project and preserving completed work. Follow the selected design and circuit documents; check exact library symbols against manufacturer data. Draw and verify all seven functional blocks, reconcile the exported netlist and BOM, and deliver the files/check report listed in the plan. Keep generic mechanical parts provisional where actual pad numbering is unavailable. Do not invent check results or declare the hardware physically validated. Do not change the fixed panel, add storage/shutdown hardware, reopen headphone selection, or order/manufacture anything as part of this task.

If multiple agents work in parallel, assign one sheet owner per block and one integration owner. Share net names/designator ranges first; avoid simultaneous edits to the same project document. If the Pro editing tool cannot safely merge separate-sheet edits, serialize CAD mutations and parallelize read-only reviews instead. A documentation or library conflict blocks only the affected circuit while independent work continues.
