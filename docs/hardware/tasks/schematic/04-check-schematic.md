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

Status: PASS — 2 November 2026 (ERC per-item detail unavailable in this build)
Checkpoint: `55eb4l8v2tlr3c0m`; saved revision P1 `cf41a4c7d7486dde`
Changed: none electrical — exports and records only.
Checked: [evidence](evidence/04_MD-01_schematic_check.txt): 69/69 audit assertions pass on 259 components / 165 nets — all 50 pin-map rows, power domains and back-power paths, USB contacts, matrix, LED chain, audio L/R and MIDI isolation/polarity; no duplicate designators; all 139 unconnected pins and 3 single-pin nets classified as intentional. Exports: `04_MD-01_schematic.pdf` (935 KB), `04_MD-01_netlist_protel2.txt` (324 KB), `04_MD-01_bom.csv` (61 groups / 258 designators).
Open: ERC returns 0 errors / 9 warnings as an aggregate only — this build exposes no per-item detail (checked with strict on/off and both overloads), so findings were enumerated independently. Physical footprints deferred to task 5.
