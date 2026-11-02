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

Status: NOT STARTED
Saved revision/evidence: —
Changed/checked: —
Open: —
