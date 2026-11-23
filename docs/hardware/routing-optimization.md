# Matrix routing optimization plan

15 November 2026 â€” **plan prepared; CAD unchanged.** Implementation belongs to the separately requested copied iteration.

## Decision

**Reassign the button matrix by physical location, then reroute its buses on a copy of the design.** This is the optimization with enough potential to justify the work. Keep the 5Ã—9 matrix, fixed panel, component positions and existing MCU pin assignments.

The geographical assignment below improves the geometry screening metric by **24.4%**. That supports a routing trial; it does not establish actual track or bottom-layer savings.

Exclude the small two-control matrix swap, matrix GPIO reordering, encoder GPIO swaps and status LED changes from this iteration. Their modeled gains are too small to justify additional routing, firmware and verification work. The existing analysis files retain those calculations for reference; they are not execution instructions.

## Baseline and success target

Live EasyEDA Pro inspection of **MD-01 / Board1 / PCB1** found:

| Fourteen matrix buses | Current routing |
| --- | ---: |
| Top track length | 2842.70 mm |
| Bottom track length | 1605.11 mm |
| Total track length | 4447.80 mm |
| Vias | 133 |

These totals exclude local switch-to-diode branches. Columns repeatedly join distant controls: COL1 alone spans SW1, SW10, SW19, SW32 and ENC02 and uses 479.99 mm of tracks. Changing the intersections addresses that physical spread directly.

**Acceptance target: at least 15% less bottom-layer matrix routing, with no increase in total matrix track length or via count, and no degradation of ground continuity.** Against the captured baseline, that means bottom tracks **â‰¤1364.34 mm**, total tracks **â‰¤4447.80 mm** and **â‰¤133 vias**. The 15% threshold is an effort/benefit decision for this plan, not a predicted result. Recalculate the limits from a fresh baseline if the source board has changed.

## Assignment to implement

Use this assignment with the **current row/column MCU GPIOs unchanged**. ENC01â€“ENC08 in this table mean push contacts only. Encoder A/B signals and the direct encoder-9 push stay unchanged. SW29 was the power switch and is now omitted (19 November 2026); it is excluded; SW42â€“SW44 are matrix controls and are included.

| Row | C1 | C2 | C3 | C4 | C5 | C6 | C7 | C8 | C9 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | SW1 | SW2 | SW3 | SW4 | SW6 | SW5 | SW7 | SW8 | SW9 |
| 2 | SW17 | SW18 | SW19 | SW33 | SW13 | SW23 | SW14 | SW34 | SW22 |
| 3 | SW44 | ENC07 | ENC08 | SW43 | SW26 | SW27 | SW16 | ENC05 | ENC06 |
| 4 | SW35 | SW21 | SW20 | SW36 | SW12 | SW32 | SW10 | SW37 | SW11 |
| 5 | SPARE | ENC03 | ENC04 | SW42 | SW24 | SW25 | SW15 | ENC01 | ENC02 |

This changes **35 controls**, retains **44 unique occupied intersections**, and leaves R5/C1 spare. Preserve every logical BUTTON/ENCODER identity. The [assignment data](tasks/pcb/evidence/05_optimization_candidate.json), field `matrix_assignments`, provides each control's physical designator, diode, logical ID, old intersection and new intersection. Ignore that file's alternative GPIO-assignment fields.

The screening calculation uses actual switch, diode, pull-up and MCU pad positions with fixed component locations. Its Manhattan spanning-tree metric falls from 4211.84 to 3185.69 mm. It ignores routing obstacles, layers, clearance and ground continuity; only the routed trial can establish whether the assignment meets the acceptance target.

## Execution sequence

1. **Copy and establish the baseline.** Duplicate the linked schematic and PCB together; preserve the original. Verify the copy's identity before edits and save a named checkpoint. Capture current matrix lengths/vias, schematicâ†”PCB connectivity and native DRC. Confirm the starting matrix assignments match the recorded source; resolve differences before applying the table.

2. **Change the copied schematic.** Apply only the specified matrix intersections on its existing single sheet. Change each switch's column contact and diode's row contact consistently. Keep local switch-to-diode branches, diode polarity, nine column pull-ups, component identities and MCU allocations intact. Prepare the updated logical control lookup from the assignment data.

3. **Import into the copied PCB and reroute the matrix.** Preserve fixed placements, unrelated copper, widths and clearance rules. Replace the affected row/column routing as a coordinated block. Prefer top-layer routes while preserving useful bottom GND corridors; use short bottom crossovers where they produce the better overall route. Check for obsolete copper left by the net changes.

4. **Verify the result.** Confirm all 44 controls occur once, all intersections are unique, every occupied position has its correctly oriented diode, and all nine column pull-ups remain. Require exact schematicâ†”PCB net agreement, no new native DRC violations and no unrouted connections. Rebuild pours and inspect ground continuity around USB, audio and the matrix corridors. Compare identical routing scopes against the baseline.

5. **Make one bounded improvement pass, then decide.** Repair specific routing defects or detours identified by the first comparison. Do not broaden into pin swaps or repeated optimization searches. Keep the iteration only if it meets the acceptance target and verification checks. Otherwise retain the original and record the measured result and reason for rejection. Apply the repository's two-attempt rule to unresolved blockers.

6. **Reconcile accepted changes.** Update controls.md, matrix-map.csv and the affected owning documents to match the accepted netlist; the pin map stays unchanged. Update implemented firmware lookup tables, or record the exact mapping for pending firmware. Reconcile BOM/netlist exports if needed. Hardware bring-up must later verify simultaneous presses and correct logical button events.

## Evidence and execution boundary

Read-only capture: **PCB1 `5d6a947680556033`**, linked **Schematic1/P1 `cf41a4c7d7486dde`**. Board2_not_in_use/PCB1_1 is excluded. Inspection checkpoint: `0m36xo839i5j03hb`, `15Nov read-only routing optimization`. The source contained 287 components and 614 vias across the whole two-layer board.

[Overview](tasks/pcb/evidence/05_optimization_overview.json) Â· [Native geometry](tasks/pcb/evidence/05_optimization_live.json) Â· [Analysis](tasks/pcb/evidence/05_optimization_analysis.py) Â· [Highlighted PCB](tasks/pcb/evidence/05_optimization_preview.png).

The research performed no CAD edits, schematic reread, native DRC or pour rebuild. Actual routing savings, connectivity and ground quality remain to be established by the execution sequence above. The owner authorized steps 1–2 of part 2. PCB import and rerouting remain outside this execution.

## Result

**PASS — steps 1–2, connectivity scope; 15 November 2026.** Corrected schematic is back in **MD-01 / Board1_optimization**, named **Schematic1_3 / P1** (`7a7b93f5d8f0067b`), linked to the existing **PCB1_2** (`b67fc9a76806b00b`). Old Schematic1_2 remains standalone as a backup; original Board1 is preserved. Dedicated live netlist read confirms 287 components, all 44 matrix intersections correct and all other electrical connectivity preserved. [Final linkage](tasks/pcb/evidence/05_opt2_final_linkage.json), [netlist](tasks/pcb/evidence/05_opt2_linked_corrected_schematic.json). Native schematic DRC/ERC remains pending due to previous session crashes; this is not a manufacturing pass. PCB import, routing and pour changes have not been performed. Next work is step 3, with import preview checked for preserved component identities before applying changes.

## Manual step 2 checklist

Work only in **Board1_optimization → Schematic1_2 → P1**, page UUID `d2f66a184ba9864e`, linked to **PCB1_2** `b67fc9a76806b00b`. The board was previously named Board1_1 and then Board1_2. Board1 / Schematic1 / PCB1 is the preserved original. **Column editing below is now complete and verified for all 44 controls; continue only the unfinished row work.**

Save a copy/backup before editing. Keep all components, MCU assignments, diode polarity, local switch-to-diode connections and nine column pull-ups. Do not import into PCB1_2 or start routing yet.

1. **DONE — switch-side column connections completed by script and netlist-verified.** The instructions below describe the completed operation; do not repeat manually. Change the switch-side column connections according to the table below. `C6` means `MATRIX_COL6`, for example. Where a column changes, set the connected wire's net name and any attached net flag to that same new name. Keep the switch's other contact and its local diode-anode connection intact. A row-only change does not require editing the column.
2. **Split the affected shared diode-row buses.** The existing buses join D10–D18; D19–D27; D32–D37 plus D42–D44; and D28–D31 plus D38–D40. Those four groups now need mixed row assignments. Remove their common row-side wiring and give each cathode (diode pin 1) its own short wire with the intended `MATRIX_ROWn` label. Preserve all anode-side wiring. Do not rename an entire shared bus: that would change several controls together. D1–D9 remain on ROW1 and their shared bus can remain. D41's individual cathode connection changes ROW5 → ROW4; update its wire and any attached flag together.
3. **Use the full assignment table above for the new row labels.** The change table below gives exact old/new intersections for the 35 reassigned controls. Other controls retain their intersections. All eight encoder matrix contacts are push contacts, not A/B.
4. **Save Schematic1_2 and stop.** Leave PCB1_2 unchanged. Tell the agent the schematic is saved and ready for a connectivity comparison.

| Switch column contact | Diode cathode | Old intersection | New intersection |
| --- | --- | --- | --- |
| SW5.4 | D5.1 | R1/C5 | R1/C6 |
| SW6.4 | D6.1 | R1/C6 | R1/C5 |
| SW10.4 | D10.1 | R2/C1 | R4/C7 |
| SW11.4 | D11.1 | R2/C2 | R4/C9 |
| SW12.4 | D12.1 | R2/C3 | R4/C5 |
| SW13.4 | D13.1 | R2/C4 | R2/C5 |
| SW14.4 | D14.1 | R2/C5 | R2/C7 |
| SW15.4 | D15.1 | R2/C6 | R5/C7 |
| SW16.4 | D16.1 | R2/C7 | R3/C7 |
| SW17.4 | D17.1 | R2/C8 | R2/C1 |
| SW18.4 | D18.1 | R2/C9 | R2/C2 |
| SW19.4 | D19.1 | R3/C1 | R2/C3 |
| SW20.4 | D20.1 | R3/C2 | R4/C3 |
| SW21.4 | D21.1 | R3/C3 | R4/C2 |
| SW22.4 | D22.1 | R3/C4 | R2/C9 |
| SW23.4 | D23.1 | R3/C5 | R2/C6 |
| SW24.4 | D24.1 | R3/C6 | R5/C5 |
| SW25.4 | D25.1 | R3/C7 | R5/C6 |
| SW26.4 | D26.1 | R3/C8 | R3/C5 |
| SW27.4 | D27.1 | R3/C9 | R3/C6 |
| SW32.4 | D32.1 | R4/C1 | R4/C6 |
| SW33.4 | D33.1 | R4/C2 | R2/C4 |
| SW34.4 | D34.1 | R4/C3 | R2/C8 |
| SW35.4 | D35.1 | R4/C4 | R4/C1 |
| SW36.4 | D36.1 | R4/C5 | R4/C4 |
| SW37.4 | D41.1 | R5/C9 | R4/C8 |
| SW42.1 | D43.1 | R4/C7 | R5/C4 |
| SW43.1 | D42.1 | R4/C6 | R3/C4 |
| SW44.1 | D44.1 | R4/C8 | R3/C1 |
| ENC01.D | D37.1 | R4/C9 | R5/C8 |
| ENC02.D | D38.1 | R5/C1 | R5/C9 |
| ENC05.D | D28.1 | R5/C4 | R3/C8 |
| ENC06.D | D29.1 | R5/C5 | R3/C9 |
| ENC07.D | D30.1 | R5/C6 | R3/C2 |
| ENC08.D | D31.1 | R5/C7 | R3/C3 |

The final matrix must contain 44 unique controls and one spare at **R5/C1**. [Logical lookup CSV](tasks/pcb/evidence/05_opt2_matrix_lookup.csv) includes all 45 positions and their unchanged GPIOs.

### Check after manual editing

Start with the dedicated schematic/netlist read; avoid the native component-pin query and schematic DRC calls that disconnected this session. Compare every pin against the saved baseline: only the specified switch column contacts and diode cathodes may change. Verify all 44 intersections, local branches, pull-ups, MCU assignments and encoder-9 direct push. A clean comparison verifies the captured connectivity; it does not replace the native DRC/ERC and PCB checks required before accepting the routed iteration. If live reading is unstable, export a **Protel2 netlist from Schematic1_2** into the repository for offline comparison instead.

## Offline row completion export

Processed owner export `hardware/easyeda/P1_optimization_backup.epro2` without live editor calls. Corrected copy: [P1_optimization_rows_completed.epro2](../../hardware/easyeda/P1_optimization_rows_completed.epro2). Changed 21 diode cathode net assignments; split four shared buses into 31 labeled stubs. All 44 columns were already correct. D12 was connected to ROW2 in the export and is corrected to ROW4. Offline exported-symbol/geometry checks verify all 44 row/column pairs, unique occupancy and preservation of all other component pin nets. [Checks](tasks/pcb/evidence/05_opt2_rows_offline_checks.json). Original export unchanged. Import/readback and native schematic DRC remain pending; PCB import/routing have not been performed. Review the corrected export in a separate temporary project before replacing the working schematic.

### Imported export verification

Dedicated live read in temporary project **test 88**, Schematic1_2/P1 `f2b125fca56dfec9`: 287 components, all 44 matrix intersections correct, zero electrical connectivity differences against the intended mapping with other pin connections preserved. Four anonymous status-LED branch names were regenerated on import; their complete pin memberships are unchanged. [Verification](tasks/pcb/evidence/05_opt2_rows_import_verification.json). This imported schematic is standalone; the temporary project's Board1/PCB1 is linked to a different schematic. Do not import it into that PCB. Transfer/link the checked schematic to the copied PCB1_2 before the separately requested PCB work. Native schematic DRC remains unperformed due to the repeated session crashes.
