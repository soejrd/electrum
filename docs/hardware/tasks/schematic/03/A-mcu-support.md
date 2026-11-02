# 3A — MCU power, reset and debug

Start after: **3.0 rows for 3A ready** · [Task 3 rules](../03-controls-display.md)
Sources: [controller](../../../controller.md) · [power connections](../../../power-connections.md)

## Scope

Finish missing Seed/G0 supply/ground/reference/battery connections and G0 bypass/bulk, reset RC and schematic debug terminals. Existing 1 November finding: U3 support absent; verify current state before adding duplicates. Preserve all existing power-management links.

## Execute and check

Apply only ready 3A rows. Use exact MCU symbol pins from controller.md/pin-map.csv; debug terminal labels suffice without physical header selection. Retain Seed module representation if electrically correct. Read back supply/reference/reset/debug net members, new passive values and preserved power links; reconcile expected count delta, then save_doc.

## Done when

3A electrical connections and support values match targets; saved read-back passes. Later GPIO/control endpoints may remain open and labelled.

## Result

Status: PASS — 2 November 2026
Saved revision/evidence: `save_doc` ok, `P1` `cf41a4c7d7486dde`; read-back 264 components (257+7)
Changed/checked: added C27 100nF and C28 4.7 µF (VDD), C29 100nF and C30 1 µF (VREF+), C31 100nF (VBAT), C32 100nF and R19 10 kΩ (NRST); connected U3.6/7/8→3V3_PANEL, U3.9→GND, U3.12→NRST, U3.45/46→SWDIO/SWCLK_BOOT0. Power-management pins preserved.
Open: `extract_circuit` ignores the `value` field — each part takes its device's value, so the correct device must be chosen; in-place replacement is rejected (pin mismatch), remove-then-add works. SWD nets stay single-pin labels until task 5 adds pads.
