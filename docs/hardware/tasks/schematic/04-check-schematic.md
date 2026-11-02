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
Checkpoint: `a5ppi9rbmyjz55ot` (final, after the jack revision); earlier `gyzmdtyyu6hzt0y9` and `8we5fatlwy8md463`; revision P1 `cf41a4c7d7486dde`
Changed: schematic cleanup and jack revision, no other connection touched. Fixed the three duplicate-net-name wires (encoder pushes re-pointed on MATRIX_COL1/3/4), placed No-Connect flags on the 42 unused pins, removed the redundant USB_SHIELD labels (`e711a14e001b5731`), then replaced the six functional jack terminals J4–J9 with five owner-soldered XKB PJ-320A jacks CN1–CN5 (pads 4=tip, 2=ring, 5=sleeve, 3=switch NC).
Checked: [evidence](evidence/04_MD-01_schematic_check.txt): 69/69 audit assertions on 258 components / 165 nets. Exports refreshed: `04_MD-01_schematic.pdf` (939,527 B), `04_MD-01_netlist_protel2.txt`, `04_MD-01_bom.csv` (60 groups / 257 designators). The netlist re-diff shows the same 165 nets with exactly 11 changed, each only the J→CN substitution.
Open: ERC 0 errors / 3 warnings (the intentional single-pin nets). Confirm the jack pad map by continuity before ordering the PCB.

Addendum 2 November 2026: `04_MD-01_bom.csv` was re-exported after later sourcing passes — the Extended→Basic substitutions with the U4 stock replacement, then 75 first-part selections covering every row that previously had no part ([assembly audit](../jlc-assembly.md)). The current export is **57 groups / 257 designators** (5,791 B, sha256 `d711304f…`); the group count fell from 60 only because rows with no supplier part now share a filled one. Connectivity is unchanged: a fresh netlist re-export re-parsed to the same 258 components, the same 165 nets and identical pin membership, with only supplier and manufacturer fields differing, so this task's PASS still holds. The netlist file in `evidence/` remains the task-4 export and now carries stale manufacturer parts.
