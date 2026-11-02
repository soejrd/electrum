# 3 — MCU support, controls, display and LEDs

Task 3 is one block of work, split into preparation plus six verifiable edit batches. Keep the existing single sheet; no PCB/panel work.

## Run order

| Call | Work | Dependency | Status |
| --- | --- | --- | --- |
| [3.0](03/00-prepare.md) | Freeze exact current→target edit list; no writes | Task 1; saved source available | PASS (2 Nov 2026) |
| [3A](03/A-mcu-support.md) | MCU supply/reset/debug support | Ready 3.0 rows | PASS (2 Nov 2026) |
| [3B](03/B-gpio-links.md) | MCU signal links | 3A | PASS (2 Nov 2026) |
| [3C](03/C-matrix.md) | Matrix re-points | 3B | PASS (2 Nov 2026) |
| [3D](03/D-encoders-pot.md) | Encoder B nets, filter removal and pot RC | 3B | PASS (2 Nov 2026) |
| [3E](03/E-oled.md) | OLED supply/I²C | 3B | PASS (2 Nov 2026) |
| [3F](03/F-leds.md) | TI buffer, MCU data and LED bulk | 3B | PASS (2 Nov 2026) |

C–F may be done in order without separate conversations when task 3 is requested in full. If the user requests a specific batch, execute only that batch and stop. No repeated whole-task inventory or new design research.

Sources, consulted only for the active batch: [controller](../../controller.md), [pin map](../../pin-map.csv), [matrix](../../matrix-map.csv), [controls](../../controls.md), [OLED](../../display.md), [LEDs](../../leds.md), [pot](../../audio.md). [A1](../completed/A1.md)/[A2](../completed/A2.md) are historical; newer findings below supersede stale counts.

## Batch execution contract

1. Prepare locally from one current saved netlist/revision. `03/evidence/03-targets.csv` owns exact per-pin edits and expected checks; do not paste that table into prose. Refresh only stale rows before use.
2. Ask the user about specific unresolved electrical choices after two targeted attempts. Existing documented wiring needs no blanket sign-off. Block only the affected rows/dependent batches; do not guess pin functions or remove controls by assumption.
3. Before writing, confirm document and target IDs plus expected current state. If it changed, revise the local diff. Replace/remove only positively identified parts, preserving unrelated nets. A net rename is not a safe substitute for disconnecting one pin from a shared wire.
4. Use supported dedicated tools first. The recorded extract_circuit wire-conflict/changed-signal-set rejections are validation limits, not transient errors to retry. Native wire edits need exact planned branch/junction targets, documented API semantics and a working checkpoint path under [EasyEDA rules](../../../easyeda.md#agent-operating-rules).
5. Apply one coherent bounded batch at a time; a batch is not necessarily one call or atomic. Split at the first uncertain edit type, verify it, then reuse the proven approach. No concurrent commands, speculative scripts, extra checkpoints or automatic retries.
6. Gate each batch: dedicated read-back → compare target net membership, values, removals/replacements and preserved neighbours → save_doc → confirm successful save. Reuse saved data for local comparisons. Record expected/actual count delta, but count alone never proves connectivity.
7. On timeout/disconnect, stop; execution is unconfirmed even if a previous sub-operation saved. Use the operation recovery rules, then inspect all intended targets before resuming; never replay the whole batch. A white editor requires user recovery, not more commands.

Update each batch's Result in place, **80 words maximum**: status/date, saved revision/evidence, changes/checks and unresolved issue. Update the parent summary below with completed batch IDs, not copied findings or a diary. Parent task passes only when all batches pass and a final combined scoped netlist/ERC check confirms their interfaces. Task 4 still owns full schematic closure.

## Starting state — recorded 1 November 2026

Reopened P1 `cf41a4c7d7486dde`, 257 components. These are prior observations; recheck only what changed.

- **3C:** 32 round buttons + 3 rectangular =35, eight matrix pushes =43 cells. A1's extra-switch alarm was false. No switch is extra or to be deleted. Wrong cells/collisions are specified in 3C.
- **3D:** 18 extra encoder filters at C34–C49/C51–C52; all 19 pull-ups stay. Pot R25 wiper pin2; A2 covers numeric diode A/K reversal.
- **3E/F:** 26-LED chain/bypasses complete; OLED power/MCU links incomplete; TI buffer replacement, bulk and PA8 link missing. Exact actions are in their batch files.
- **3A/B:** MCU support and many GPIO links absent; power-management pins already partly wired. Prior aggregate count conflicts with its wired-pin list; derive exact affected pins, not a guessed total.
- **Tools:** `extract_circuit` will not re-point an already-wired pin by itself; `external_rm_connect` + `external_connect` does, and a device replacement needs remove-then-add. Native wire/net edits via `execute_js` work — there are no crashes on this Windows host (see the [agent operating rules](../../../easyeda.md#agent-operating-rules)); the 1 November freeze reports were macOS.

## Result

Status: 3.0, 3A–3F PASS — 2 November 2026; task 3 complete
Saved revision/evidence: `P1` `cf41a4c7d7486dde` saved; 259 components. Frozen [03-targets.csv](evidence/03-targets.csv), 208 rows.
Changed/checked: all six batches applied and verified; the combined scoped netlist check passes every interface (43 matrix cells, 5 rows, 9 encoders, pot RC, OLED I²C, LED buffer/bulk/chain). Scoped ERC: 0 errors, 9 warnings.
Open: optional OLED pull-up footprints deferred to task 5; `ENC9_PUSH` rename not applied; R1 0805→0603 in task 5. Task 4 owns full closure and ERC detail.
