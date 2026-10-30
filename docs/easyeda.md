# EasyEDA Pro workflow

For drawing sheets, wiring and checks, follow the [schematic plan](hardware/schematic-plan.md). The [hardware index](../hardware.md) links to current circuit specifications.

## Project and PCB

Use the existing Pro project and linked PCB. Save a checkpoint before bulk edits; update the linked PCB as the schematic evolves rather than creating disconnected copies of footprints.

Mechanical placement may begin while the schematic is incomplete. Preserve the fixed panel geometry. Before routing, complete the schematic/netlist checks and confirm actual component pad mapping.

## Placement constraints

- Seed: two 1×20 sockets, 2.54 mm pitch and manufacturer row spacing; confirm orientation, insertion height and underside clearance.
- Reserve space for its micro-USB plug, cable bend/strain relief, BOOT/RESET and debug access.
- Match jacks, 9 mm B10K pot, switches, encoders and OLED connector to purchased drawings. Generic names do not determine footprints.
- Keep audio input/returns away from LED current and charge-pump loops. Maintain continuous ground and short local bypass paths.
- Keep USB data paired over ground; locate connector ESD nearby. Route power paths for the documented current budget.

## LED schematic and layout

Use the exact [LED circuit](hardware/leds.md): individual bypass capacitors, buffer and first-data resistor. Preserve LED orientation and chain continuity. Keep light-guide clearance and service access; test optical fit before committing all positions.

## Release sequence

1. Finish schematic checks and exports from the execution plan.
2. Update the linked PCB; confirm transferred nets, footprints and fixed-panel alignment.
3. Complete routing, clearance/current-path review, DRC and assembly/3D inspection.
4. Reconcile exported BOM/placement files with actual JLCPCB assembly eligibility and stock.
5. Perform prototype bring-up using the checks in the owning circuit documents.

A clean ERC/DRC result does not establish measured electrical performance. Manufacturing and ordering are separate from schematic completion.
