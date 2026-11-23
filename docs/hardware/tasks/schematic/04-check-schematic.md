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

Status: PASS — requested sourcing/assembly-only update, 14 November 2026; not a new full-sheet ERC approval.
Checkpoint: `c7e6imdnb3n7gxsy`; operation `mutation:192cf218`; Schematic1 P1 `cf41a4c7d7486dde`.
Checked all 98 non-C62 references in the owner's replacement list against live supplier codes and manufacturer part numbers: already exact matches, no replacements needed. [Checked reference list](evidence/04_2026-11-14_parts_plan.json).
C62 retains CC0603CG100V221JN / C54916667, 220 pF C0G, footprint and geometry; BOM inclusion disabled with explicit factory-DNP/owner-hand-fit note. Readback confirms BOM=false and PCB=true. Assembly policy, audio and BOM documentation reconciled. No PCB operations or connectivity edits; no new ERC/bench claims. Manufacturing BOM/placement must be refreshed/filter C62 before ordering. Earlier full-sheet checks and exports below are historical.

Addendum 2 November 2026: `04_MD-01_bom.csv` was re-exported after later sourcing passes — the Extended→Basic substitutions with the U4 stock replacement, then 75 first-part selections covering every row that previously had no part ([assembly audit](../jlc-assembly.md)). The current export is **57 groups / 257 designators** (5,791 B, sha256 `d711304f…`); the group count fell from 60 only because rows with no supplier part now share a filled one. Connectivity is unchanged: a fresh netlist re-export re-parsed to the same 258 components, the same 165 nets and identical pin membership, with only supplier and manufacturer fields differing, so this task's PASS still holds. The netlist file in `evidence/` remains the task-4 export and now carries stale manufacturer parts.

Addendum 9 November 2026: this task's PASS covers revision `cf41a4c7d7486dde` (258 components then; 277 now, after the later SW29/J3 and test-point additions). That revision's fixed panel was missing the sixth switch of the yes/no/up/down/left/right array, and no revision recorded the drop. Owner correction, applied to the owner's schematic **Schematic1** `cf41a4c7d7486dde`: added **SW37** (B3F-4055) with matrix diode **D41** (1N4148W) on row 5 / column 9 = `BUTTON_36`. Pre-edit checkpoint `8o3tviuq5zgicqs3`; apply operation `mutation:448637e4` (reported complete, document saved). A first attempt was mistakenly applied to `Schematic1_1` `38b937ff1294ed6e` and has been reverted by restoring checkpoint `c3xwdv8a2qwasvdv`; that page reads 277 components with no SW37/D41. [controls.md](../../controls.md#matrix) and [matrix-map.csv](../../matrix-map.csv) now state 36 buttons / 44 populated positions. Verification (9 November 2026, after the editor was reopened): the Schematic1 read-back shows 279 placed components with no duplicate designators, `SW37.4 → MATRIX_COL9`, `SW37.2 → $1N242 → D41.2`, `D41.1 → MATRIX_ROW5`, and real wire primitives from each pin to its net port. The exported Protel2 netlist confirms `SW37-4` on `MATRIX_COL9` (with SW9/18/27, ENC01.D, U3.41/PD9 and R61.2), `D41-1` on `MATRIX_ROW5` (with U3.49/PC9 and the encoder-push diodes D28–D31/D38–D40) and `SW37-2`/`D41-2` sharing `$1N242`; the diode direction matches the other 43 positions and both parts carry the correct C84931/C81598 devices with "Convert to PCB: yes". Native schematic DRC returned **0 errors** and one warning group (6 warnings) that this build reports only as a grouped count, so it is unattributed and no pre-change baseline was captured. No separate evidence file was added; the earlier disconnect (`mutation:b438853f`) affected only a read. Same revision, same day: the retired rear-switch harness connector **J3** was removed and the on-board slide switch **SW29** (SK12D07VG5, C431548, `SW-TH_SK12D07VG5-1`) added with pin 3 → `VBUS_PORT` and pin 2 → `PWR_IN`; checkpoint `a76zo9y6hx7xoo1k`, operation `mutation:c91b42c2`. The exported netlist shows J3 absent, `SW29-3` joining `VBUS_PORT` (J1 VBUS, D46, D49, VBUS probe) and `SW29-2` joining `PWR_IN` (U2.5, U4.2, R30/R34/R38, C54/C57), with "Convert to PCB: yes" and no duplicate designators; DRC unchanged at 0 errors / 6 grouped warnings.
