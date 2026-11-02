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

Status: PASS — 2 November 2026
Checkpoint: `gyzmdtyyu6hzt0y9` (final, after the ERC cleanup); earlier `8we5fatlwy8md463` and `wxq0t6vj6cjjfct2`; revision P1 `cf41a4c7d7486dde`
Changed: ERC cleanup only, no connection changed. Fixed the three duplicate-net-name wires the ERC flagged (encoder pushes re-pointed on MATRIX_COL1/3/4), placed No-Connect flags on the 42 intentionally unused pins, and removed the redundant USB_SHIELD labels by redrawing that wire as `e711a14e001b5731`.
Checked: [evidence](evidence/04_MD-01_schematic_check.txt): 69/69 audit assertions on 259 components / 165 nets — all 50 pin-map rows, power domains and back-power paths, USB contacts, matrix, LED chain, audio L/R, MIDI isolation/polarity; no duplicate designators. Exports: `04_MD-01_schematic.pdf` (931,581 bytes, re-exported after the cleanup), `04_MD-01_netlist_protel2.txt`, `04_MD-01_bom.csv` (61 groups / 258 designators). The netlist re-exported after the cleanup is byte-identical (SHA-256 `6F3A0064…C4A7F`).
Open: ERC 0 errors, warnings 9 → 6 → 4 → 3; the three left are the intentional single-pin nets (MIDI_IN_SLEEVE_ISO, SWDIO, SWCLK_BOOT0) — all explained in the evidence. `sch_Drc.check()` exposes no per-item text in this build. Physical footprints deferred to task 5.
