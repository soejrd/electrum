# 5 — Build the PCB

Start after: task 4 passed and this PCB task requested · [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), [hardware](../../../../hardware.md), saved schematic/netlist from task 4

**Owner-led placement/routing.** Agents support with guidance or review; do not move or route PCB parts unless the owner explicitly asks. Use the [designator placement guide](../../pcb-placement.md) while placing support components.

## Starting findings

A1/A2 physical footprint, socket/pot/encoder pad and mechanical questions were deferred. Their electrical symbol checks do not validate PCB footprints. Inspect the existing PCB now, not during tasks 1–4.

## Do

Validate actual footprint pad mappings and connector/module/control dimensions; ask after two unsuccessful attempts where essential information is missing. Preserve the existing linked board and fixed panel. Import/update the completed schematic, compare nets, place missing parts and route power, ground, USB, analogue and control signals. Respect local bypass/pump loops, return paths, access/clearance and current requirements. Reuse valid existing PCB work.

## Done when

Footprints and fixed-panel alignment confirmed; all intended nets transferred and routed, no unexplained unrouted connections. Save board/checkpoint and record remaining issues for task 6. No manufacturing order.

## Result

Status: NOT STARTED
Checkpoint: —
Changed: —
Checked: —
Open: —
