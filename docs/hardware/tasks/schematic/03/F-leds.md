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

Status: PASS — scoped replacement-LED schematic check, 26 November 2026.
Schematic1_3/P1 `7a7b93f5d8f0067b`; checkpoint `n0c1224ty6pgiayc`, native netlist `mutation:9e9e8af9`. No CAD edits.
All 26 are SK6805-EC20/C2890036: 1=GND, 2=DIN, 3=5V_MAIN, 4=DOUT, matching the [current manufacturer sheet](https://datasheet.lcsc.com/datasheet/pdf/07c49d22a06f35d4be5cf08c9e5213a0.pdf?productCode=C2890036). Verified 25 consecutive links without extra branches, buffer→330 Ω→LED1, LED26 DOUT open, C1–C26 bypass, buffer/pull-down and bulk.
Circuit/BOM documentation now specifies SK6805-EC20/C2890036; no PCB, new DRC or hardware validation claimed.
