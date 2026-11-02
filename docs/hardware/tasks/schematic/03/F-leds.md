# 3F — LED buffer and bulk

Start after: **3B passed; 3.0 rows for 3F ready** · [Task 3 rules](../03-controls-display.md)
Sources: [LED circuit](../../../leds.md)

## Scope

The 26-LED chain and per-LED 100 nF were verified complete. U1 is UMW and must become TI C7484; MCU_LED needs PA8 linkage; 470 µF bulk absent. R1 was reported 0805 versus BOM 0603: check value/rating electrically; final footprint selection belongs to PCB task 5, not this batch.

## Execute and check

Replace U1 by verified pin function while preserving OE/GND/data/power wiring. Link PA8 to buffer input, retain 100 kΩ pull-down and first-data resistor; add 470 µF / 10 V bulk on 5V_MAIN only if absent. Do not duplicate valid bypass caps or replace LEDs because their official footprint name includes WS2815C. Read back U1 inputs/output/OE/supply, all 26 LED chain links, final DOUT NC, bypass/bulk and PA8; reconcile count delta, save_doc.

## Done when

Buffer is TI C7484, connections and reset-low data state correct; 26-LED chain preserved, bulk/polarity correct and branch on 5V_MAIN. Deferred R1 footprint note does not block electrical completion.

## Result

Status: PASS — 2 Nov 2026
Saved revision/evidence: `save_doc` ok, `P1` `cf41a4c7d7486dde`; 259 components read back (258−1+2)
Changed/checked: U1 replaced with TI C7484 by remove-then-add (pins verified: OE#/GND→GND, A→MCU_LED, Y→$1N241, VCC→5V_MAIN); R1.1 was re-linked to U1.Y after the removal dropped it; added C73 470 µF/10 V on 5V_MAIN. 26-LED chain, per-LED 100 nF, R2 pull-down and the unconnected final DOUT verified.
Open: R1 remains 0805 against BOM 0603 — footprint selection belongs to task 5.
