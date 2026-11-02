# 3D — Encoder nets and pot filter

Start after: **3B passed; 3.0 rows for 3D ready** · [Task 3 rules](../03-controls-display.md)
Sources: [controls](../../../controls.md) · [pot](../../../audio.md)

## Scope

Rename the second rotation-contact nets ENC1_C…ENC9_C to their agreed B names, keeping common contacts grounded. Recorded removal candidates: C34–C49, C51–C52, eighteen 10 nF encoder filters. Retain all nineteen encoder/push pull-ups. Pot R25 wiper=pin2; end pins1/3 require the documented 3V3_PANEL/GND wiring. Resolve pins4/5 by function; do not tie them on assumption.

## Execute and check

Confirm each capacitor identity/value/endpoints before removal; remove only the eighteen proven A/B filters and their exclusive stubs. Rename complete intended rotation nets without altering commons or merging encoders. Add the missing 1 kΩ wiper resistor and 100 nF ADC capacitor only if absent. Read back 18 rotation inputs, commons/pull-ups, PC8 and pot RC; check removed IDs and expected component delta; save_doc.

## Done when

Nine distinct A/B pairs correct, common=GND; intended filters removed and pull-ups preserved; B10K wiper reaches PA0 through 1 kΩ with 100 nF to GND.

## Result

Status: PASS — 2 Nov 2026 (ENC9_PUSH rename not applied)
Saved revision/evidence: `save_doc` ok, `P1` `cf41a4c7d7486dde`; read-back 258 components (274−18+2)
Changed/checked: removed the eighteen 10 nF filters; renamed ENC1_C…ENC9_C to ENCn_B (zero mismatches; nine A/B pairs, commons GND); added R21 1 kΩ + C50 100 nF; R25 1→3V3_PANEL, 2→POT_WIPER, 3→GND, 4/5 NC.
Open: the optional ENC9_SW_D→ENC9_PUSH rename was reverted — its name-bearing wire refuses modification, and renaming only the MCU stub split PC8 off the push.
