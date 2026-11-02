# 3C — Correct matrix connections

Start after: **3B passed; 3.0 matrix rows ready** · [Task 3 rules](../03-controls-display.md)
Sources: [matrix](../../../matrix-map.csv) · [controls](../../../controls.md)

## Scope

The 1 November netlist resolves A1: 32 round plus three rectangular buttons =35, plus eight encoder pushes =43 of 45 cells. No extra switch may be deleted. Recorded wrong cells: SW32 orphan MATRIX_COL1; SW33–36 on COL6–9; ENC01 at (4,1); ENC05 at (5,1); ENC02/06, ENC03/07 and ENC04/08 collide. Verify these exact current nets before editing; target cells come from matrix-map.csv.

## Execute and check

Repoint only identified pin branches/stubs and merge only the intended column alias. Use dedicated tools where supported. Earlier extract_circuit attempts rejected changed signal sets/wired-pin re-points; do not repeat those rejects or delete/recreate groups to evade them. A scoped native wire edit is allowed only for exact planned primitives after API lookup and a working checkpoint path. One proven small re-point/read-back precedes remaining same-type re-points. Preserve diode A/K direction, pull-ups and neighbouring branches. Read back all 43 cells including spare locations and PC8 direct push, then save_doc.

## Done when

Every button/push occupies its intended unique cell; two spare positions, correct diode direction, no orphan column alias or collisions. Counts and unaffected connections preserved.

## Result

Status: PASS — 2 Nov 2026
Saved revision/evidence: `save_doc` ok, `P1` `cf41a4c7d7486dde`; read-back 274 components (265+9)
Changed/checked: re-pointed SW33–36 to MATRIX_COL2–5 and the eight encoder pushes to their target columns; added R53–R61, nine 10 kΩ column pull-ups. All 43 cells match matrix-map.csv with zero net mismatches, no orphan aliases, diode A/K direction preserved.
Open: none. The encoder push wires carried hidden COL aliases that blocked re-pointing until those alias stubs were deleted.
