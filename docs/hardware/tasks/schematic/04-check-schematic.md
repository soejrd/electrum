# 4 — Check the complete schematic

Start after: tasks 1–3 · [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), [power pins](../../power-connections.md), [pin plan](../../pin-clock-plan.md), [pad map](../../pin-map.csv), [matrix](../../matrix-map.csv)

## Starting findings

[A1](../completed/A1.md) reported 14 schematic ERC warnings without individual details. Obtain actionable detail now; an unavailable check cannot count as passed. A1/A2 are completed inspections, not evidence that circuits were fixed.

## Do

Audit the full single-sheet netlist: power domains/back-power paths, USB contacts, MCU pins, matrix, LED chain, audio L/R and MIDI isolation/polarity. Reconcile BOM quantities, ratings, DNP and document changes. Run full schematic ERC, duplicate-designator and unconnected-pin checks; resolve or individually explain every finding. Export saved schematic PDF, netlist and BOM into this task folder’s evidence directory; use 04-prefixed files.

## Done when

Complete electrical schematic and exports identify one saved revision; netlist/pin/BOM review passes, no unexplained ERC findings. Unknown physical footprints remain a concise deferred list for task 5. Stop before PCB work.

## Result

Status: NOT STARTED
Checkpoint: —
Changed: —
Checked: —
Open: —
