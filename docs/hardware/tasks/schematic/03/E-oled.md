# 3E — OLED

Start after: **3B passed; 3.0 rows for 3E ready** · [Task 3 rules](../03-controls-display.md)
Sources: [OLED](../../../display.md)

## Scope

OLED1 VCC was unconnected; local SCL/SDA need mapping to OLED_SCL/OLED_SDA and G0 PB6/PB7. Check actual current nets and existing module pull-ups first. No footprint/mechanical inspection.

## Execute and check

Wire 3V3_PANEL/GND and correct clock/data nets. Add optional pull-up footprints/parts only as specified in display.md; use documented DNP state when module pull-ups are unknown, rather than assuming extra parallel resistors are needed. Read back OLED and MCU endpoints, pull-up rails/values/population; save_doc.

## Done when

OLED electrical supply and I²C links correct; optional pull-up state explicit. Unknown physical connector pad assignment is deferred to PCB work.

## Result

Status: NOT STARTED
Saved revision/evidence: —
Changed/checked: —
Open: —
