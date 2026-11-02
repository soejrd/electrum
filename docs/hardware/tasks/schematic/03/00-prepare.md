# 3.0 — Prepare the exact edit list

Start after: **Task 1; saved source available** · [Task 3 rules](../03-controls-display.md)
Sources: [pin map](../../../pin-map.csv) · [matrix](../../../matrix-map.csv) · [A2 findings](../../../tasks/completed/A2.md)

## Scope

While the editor is blocked, prepare offline from saved evidence and mark unverified current-state rows provisional; make no live calls until prior outcomes are settled. Use the latest saved netlist and existing findings, not another open-ended research pass. Freeze the exact target-versus-current electrical diff for batches 3A–3F. Verify only stale or missing facts with a dedicated read; no editor writes, exploratory JavaScript, PCB or panel reads. Resolve RK09 pins 4/5, electrical button IDs, column-net naming, encoder B scope and SWD terminal functions from existing evidence; after two targeted attempts, ask the user about the specific unresolved choice. No blanket sign-off is required for already-settled wiring.

## Execute and check

Create one machine-readable `evidence/03-targets.csv` here, with columns `batch,operation,target_id,designator,pin,current_net,target_net,value_or_part,expected_check,state`. Include exact pin/primitive targets, affected wire stubs/junctions for re-points, and preservation checks for every removal/replacement. Use operation add/connect/repoint/rename/remove/replace. Verify that each rename is electrically local and that replacing a device preserves intended pin functions. Unknown rows are BLOCKED, not guessed. Record expected count delta per batch in the file or its check rows. Keep calculations/diff processing outside the editor.

## Done when

Every intended edit and protected connection has a deterministic target/check. Relevant ambiguities are resolved or explicitly blocked; unrelated work remains executable. The target list identifies its source netlist/revision. No mutations performed.

## Result

Status: PASS — 2 November 2026
Saved revision/evidence: live sheet P1 `cf41a4c7d7486dde`, 257 components; frozen [03-targets.csv](../evidence/03-targets.csv), 208 rows
Changed/checked: no mutations. Resolved from evidence: RK09 pins 4/5 = frame terminals (NC); SW32–36/SW43/SW42/SW44 = BUTTON_28–35; B scope ENC1_C–ENC9_C → ENCn_B; SWD = labels only; D1 = pin-map MATRIX_COLn. Deltas +7/+1/+9/−16/+2/+1.
Open: resolved after 3B — native wire/net edits and the checkpoint path work normally on this Windows host (previous crash reports were macOS). Outstanding: child-process writes under `docs/` are ACL-denied, so evidence files are placed with the agent file tools.
