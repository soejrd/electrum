# 3 — Finish MCU support, controls, display and LEDs

Start after: task 1; may be done before task 2 · [Plan/rules](../../schematic-plan.md)
Circuit sources: [controller](../../controller.md), [pin map](../../pin-map.csv), [controls](../../controls.md), [matrix](../../matrix-map.csv), [OLED](../../display.md), [LEDs](../../leds.md), [pot](../../audio.md)

## Starting findings

Read [A1 inventory](../completed/A1.md) and [A2 verified mappings](../completed/A2.md). U3/U5 support is unwired, pot incomplete, 26-LED chain exists, OLED incomplete, control counts/matrix differ. A2 records free designators, net renames, RK09 wiper pin 2 and C81598 reversed numeric A/K mapping. U1 must become TI C7484; the LED land-pattern name alone is not a mismatch.

## Do

Complete Seed/G0 supplies/reference/reset/debug/UART and remaining GPIO links. Finish matrix, encoder contacts/pull-ups, pot RC, OLED, LED buffer/bypass/bulk. Resolve the actual matrix counts and extra encoder capacitors electrically; preserve valid connections and the fixed control count. Replacing diodes requires retaining anode-to-switch/cathode-to-row connectivity despite changed pin numbering. Reconcile pin/matrix maps with deliberate corrections. Ask under the two-attempt rule rather than guessing which extra switch to delete.

## Done when

All MCU support and control/display/LED nets checked; 35 buttons plus eight pushes occupy 43 matrix positions, ninth push PC8; 18 rotation inputs, B10K ADC RC and 26-LED chain correct. Save and check connectivity/counts/scoped ERC; document unresolved electrical blockers.

## Live-sheet findings (1 November 2026)

Read from the reopened page `P1` (`cf41a4c7d7486dde`, 257 components) after the editor restart. No edit was applied before the crashes.

- **Matrix population is not a mismatch.** 32 round `SW1–27`, `SW32–36` + 3 rectangular `SW42–44` = 35 buttons; with eight matrix encoder pushes that is 43 occupied cells of 45. A1's 36-switch/44-diode count is a **false alarm**; there is no spare switch and none may be deleted.
- **Wrong cells, not wrong parts.** `SW32` is on orphan `MATRIX_COL1`; `SW33–36` are four columns late on `COL6–COL9`. Encoder pushes collide: `ENC02`/`ENC06` both (5,2), `ENC03`/`ENC07` (5,3), `ENC04`/`ENC08` (5,4), `ENC05` (5,1), `ENC01` at (4,1) instead of (4,9). Target cells are `matrix-map.csv`.
- **Encoders:** all nine sit on `ENCn_C` with `ENCn_A`; A2 requires the B contact net to be `ENCn_B` (pin `B` is the second rotation contact, `C` is common to GND). 18 extra 10 nF A/B capacitors `C34–C49, C51–C52` contradict `controls.md` ("start without extra debounce capacitors"). All 19 pull-ups are correct and stay.
- **Pot `R25`** (RK09, wiper = pin 2 per A2) still unwired: pin 1 to `3V3_PANEL`, pin 2 via 1 kΩ to `PA0` with 100 nF, pin 3 to `GND`. No 1 kΩ/100 nF fitted yet.
- **OLED `OLED1`** has `SCL`/`SDA` on local nets `SCL`/`SDA` (not `OLED_SCL`/`OLED_SDA`), `VCC` unconnected; pull-ups not placed.
- **LEDs:** 26-LED chain and per-LED 100 nF are complete. Missing: 470 µF bulk, buffer `U1` is the UMW device (BOM requires TI `C7484`), and `MCU_LED` is not linked to `PA8`. `R1` is 0805, BOM says 0603.
- **MCU support absent:** 44 of 50 `pin-map.csv` rows are unconnected on `U3`, including VDD/VSS/VREF+/VBAT pin 6–9, `NRST` (12), SWD (45/46), all matrix/encoder GPIOs, `PA2`/`PA3`, `PA8`, `PB6`/`PB7` and `PC8`. Only `PF0`, `PF1`, `PA1`, `PA4`, `PB10–PB13` are wired. No reset RC, SWD pads, UART pull-up or Seed link exists yet.
- **Tooling blocker:** `extract_circuit` cannot re-point already-wired pins (25+ net ports returned "wire conflict"), and its replacement path (`rm_components` + same designator) only accepts a component whose **signal set is unchanged**, so it cannot move a pin to another net. A scoped wire-level edit (`sch_PrimitiveWire.setState_Net` and breaking the short stub) is the correct mechanism.

## Result

Status: BLOCKED (editor crashes) — 1 November 2026. No schematic change applied; sheet re-read intact at 257 components after restart.
Checkpoint: `y959vnty1aguwsno` (read-only, healthy); `mutation:9dbd9412` (write) and `mutation:bd930e8b` (read-only export) disconnected with unknown outcome, not replayed.
Changed: none in EasyEDA; this task file only.
Checked: every block recorded here rederived from the live netlist. A1's ambiguous 36-switch/44-diode count is a **false alarm** — 32 round + 3 rectangular = 35 buttons in 43 of 45 cells; no switch is extra or to be deleted.
Open: matrix cell, encoder-net, pot, OLED, LED-bulk and MCU-support connections all remain. Two consecutive disconnects, one read-only, so no further editor calls were made. `extract_circuit` cannot re-point wired pins, and its replacement path rejects changed signal sets; a scoped wire edit (`sch_PrimitiveWire.setState_Net`) is required.
