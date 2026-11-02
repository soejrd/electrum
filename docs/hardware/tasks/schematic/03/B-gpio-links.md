# 3B — MCU signal links

Start after: **3A passed; 3.0 rows for 3B ready** · [Task 3 rules](../03-controls-display.md)
Sources: [pin map](../../../pin-map.csv) · [Seed allocation](../../../pin-clock-plan.md) · [controller](../../../controller.md)

## Scope

Connect five rows, nine columns, eighteen encoder rotation inputs, direct ninth push PC8, PA2/PA3 UART, PA8 LED, PB6/PB7 OLED and PA0 pot endpoints. Preserve already-wired sense/CC/enable/fault pins. The prior report says “44 of 50 rows” unconnected but also lists more wired rows; derive the exact list from source connectivity, not that inconsistent total.

## Execute and check

Apply ready 3B pin/net connections from pin-map.csv and targets. Connect to intended named nets; do not globally rename/merge existing wrong matrix cells to force this gate green. Explicitly list endpoints owned by later batches. Read back every targeted G0/Seed pin and preserved power-management pin; verify UART crossing/pull-up rail. Save_doc.

## Done when

MCU endpoints match the frozen pin map with no unintended net joins. GPIO linkage passes; matrix cells, pot, OLED and buffer completion remain later batch gates.

## Result

Status: PASS — 2 Nov 2026 (one 3C-scoped residual)
Saved revision/evidence: `save_doc` ok, `P1` `cf41a4c7d7486dde`; 265 components read back
Changed/checked: added R20 4.7 kΩ; wired U3 rows/columns, 18 encoder inputs, PC8 push, crossed Seed UART, PA8→MCU_LED, PA0→VOLUME, PB6/PB7→OLED. All 38 U3 targets and the preserved sense/CC/enable/fault pins verified; columns renamed MATRIX_COL1–9.
Open: rename refused (`modify failed!`) on five encoder-push stubs; ENC01/07/08.D stay on ENCn_SW_D, ENC02–06.D on COL1–4 — 3C re-points all eight. `execute_js` checkpoint path healthy.
