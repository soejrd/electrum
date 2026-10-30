# Power circuit baseline

> **Superseded architecture — 30 October 2026.** Values below were calculated for the retired discrete H743/codec/PHY architecture. CC/eFuse/standby concepts remain the starting point, but the Seed input path, headphone supply, retained buck loads, thresholds and current budget require recalculation. These values are not a released Seed power circuit. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

26 October 2026 · [Architecture](power.md) · [Budget](power-budget.md) · Component values for schematic entry; bench validation remains required.

## Rails and limits

Keep the four selected power ICs. Move the OLED to **3V3_MAIN**; **3V3_STBY** supplies G0B1, CC detection, the passive master pot and the rear red LED. Design actual standby load below **40 mA**; retain the conservative **80 mA USB-input reservation**. No OLED/RGB activity before source acceptance.

Reduce the enforced LED allocation from 1.10 A to **1.00 A**, including its buffer. With the existing 1.30 A main 3.3 V allocation and 50 mA input reserve, the allocation becomes `4.29/(4.35×0.85)+1.00+0.08+0.05 = 2.29 A`. Account for OLED load in the main allocation before release. This change creates room for protection tolerances; it does not establish measured consumption.

All capacitors below are X7R/X5R unless specified. Check **effective capacitance after voltage bias**, tolerance and temperature. Raw-port capacitance stays small; the 470 µF LED reservoir, buck capacitors and codec bulk sit after the eFuse. No bulk capacitor upstream to hide a weak source.

## CC and standby wiring

Use the **LAI** datasheet, not the older TUSB320 pin variant.

| TUSB320LAI pin | Connection |
| --- | --- |
| 1 CC1; 2 CC2 | Separate receptacle CC pins; internal Rd, no extra 5.1 kΩ pair |
| 3 PORT; 5 ADDR | GND: sink/UFP and I²C address **0x47** |
| 4 VBUS_DET | Raw VBUS through **900 kΩ, 1%** |
| 6 INT_N | G0 interrupt; **10 kΩ** pull-up to standby |
| 7 SDA; 8 SCL | Standby-only G0 I²C2; **4.7 kΩ** pull-ups to standby |
| 9 ID | Unconnected in sink-only design |
| 10 GND; 11 EN_N; 12 VDD | Ground; ground for permanently enabled LAI; standby with local **100 nF** |

Do not confuse detected `0x08[5:4]=11` (3 A) with advertised-current field `0x08[7:6]`. Require an ordinary source attachment, no accessory, the detected 3 A state and the accepted voltage window. Read/clear interrupts and re-read status; also poll while running. Hold main off during CC initialization. [TI TUSB320LAI, pins/registers/initialization](https://www.ti.com/lit/ds/symlink/tusb320lai.pdf).

TLV70433DBVR: **1 GND, 2 IN raw VBUS, 3 OUT standby, 4/5 NC**. Use **100 nF / 25 V** at IN and **2.2 µF / 10 V** at OUT, guaranteeing ≥1 µF effective. At 5.5 V/40 mA it dissipates approximately 88 mW. Its dropout differs between legacy/new silicon; 80 mA is a budget reserve, not a validated continuous LDO load. Verify ≥3.0 V standby at the lowest accepted VBUS and temperature so CC I²C remains valid. G0 brownout/reset must drop main enable. [TI TLV704, pinout and dropout](https://www.ti.com/lit/ds/symlink/tlv704.pdf).

## Main eFuse

TPS259470ARPWR pin connections:

| Pin | Circuit |
| --- | --- |
| 1 EN/UVLO | G0 **PB12 MAIN_REQUEST** through **1 kΩ**, **100 kΩ** to GND; active high, reset defaults off |
| 2 OVLO | **34.0 kΩ** from raw VBUS, **10.0 kΩ** to GND, both **0.1%** |
| 3 AUXOFF | MAIN_READY input, **10 kΩ** to standby; indicates completed inrush, not a 3.3 V power-good comparator |
| 4 FLT | G0 interrupt, **10 kΩ** to standby; active low |
| 5 IN; 6 OUT | Raw VBUS with **100 nF / 25 V** locally; switched +5V_MAIN |
| 7 dVdt | **10 nF, 5%, C0G or stable film/ceramic, 25 V** to ground |
| 8 GND | Ground plane with manufacturer land pattern |
| 9 ILM | **1.30 kΩ, 1%** to ground |
| 10 ITIMER | Leave open for fastest overcurrent response; no transient-blanking capacitor |

Calculated design points:

- `ILIM = 3334/1300 = 2.565 A`. Using ±10% IC accuracy and ±1% resistor gives approximately **2.285–2.850 A**. Upper limit plus 80 mA standby and 50 mA reserve is **2.980 A**. Lower limit exceeds the revised 2.210 A allocation downstream (including the 50 mA reserve) of the switch, but leaves little margin: measure before relaxing any ceiling. This bounds the steady current-limit setting; short-circuit response can briefly exceed 3 A.
- OVLO nominal is `1.20×(1+34/10) = 5.280 V`. Using reference limits 1.183–1.223 V, 0.1% resistor extremes and ±0.1 µA leakage ×34 kΩ gives **5.194–5.393 V** rising. Falling nominal is **4.796 V**. This deliberately rejects some otherwise valid upper-voltage USB-C sources; a stable nominal 5 V source remains the requirement. It avoids adding a 5 V regulator while keeping the calculated trip below 5.5 V. OVLO disconnects rather than clamping: validate transient overshoot and LED limits on the real board.
- `SR ≈ 2000/10000 = 0.20 V/ms`; nominal 5 V rise is **25 ms**. A 470 µF reservoir alone takes about **94 mA** charging current. Reserve ≤1,000 µF equivalent switched input capacitance: nominal charging current ≈200 mA. These are typical timing calculations, not guaranteed maxima. Keep LEDs black and MCU/audio load low during ramp.
- EN is a logic enable here. The **hardware input UVP remains the IC's approximately 2.53 V threshold**, not a programmable 4.5 V UVLO. Firmware accepts startup only at 4.80–5.15 V and disables main below 4.70 V or above 5.20 V; account for ADC accuracy. Hardware OVLO may trip first at its lower tolerance limit. Buck internal UVLO and MCU brownout provide independent low-voltage behavior. A gated 4.5 V hardware divider would require extra circuitry and is outside this lean baseline.

[TPS25947 primary datasheet, variant table, electrical limits and equations 4/7](https://www.ti.com/lit/ds/symlink/tps25947.pdf). Do not substitute PG/PGTH wiring from another family member.

## Main buck and input protection

AP63203WU-7: **1 FB** senses 3V3_MAIN at output capacitors; **2 EN** to +5V_MAIN; **3 VIN** to +5V_MAIN; **4 GND**; **5 SW** through **3.9 µH** shielded inductor to output; **6 BST** through **100 nF** to SW. Use **10 µF / 16 V** input plus 100 nF local, **2×22 µF / 10 V** output; guarantee ≥22 µF combined effective output capacitance. Specify inductor ±20%, ≥3 A saturation and ≥2 A thermal rating, DCR ≤100 mΩ; Use **Sunlord SWPA4030S3R9MT, C96899**, 4×4×3 mm, as the starting inductor: 3.9 µH ±20%, 74 mΩ maximum DCR, 3 A saturation and 2.1 A heat-current catalogue limits. Check the manufacturer’s current-drop/temperature-rise definitions and derating at the actual board temperature, as well as converter fault-current behavior; current assembly stock remains a BOM check. [Sunlord SWPA series](https://www.sunlordinc.com/uploads/files/20221122/SWPA%20series%20of%20SMD%20Power%20Inductor.pdf), [LCSC C96899](https://www.lcsc.com/product-detail/C96899.html). At 5.5 V, 1.1 MHz and minimum 3.12 µH, calculated ripple ≈0.385 A and peak at 2 A ≈2.193 A. Check saturation across temperature and converter fault behavior. Follow the short input loop and FB routing in the [current Diodes datasheet, table 2/layout](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf).

Place **Littelfuse SMF6.0A** from raw VBUS to ground at the connector, cathode to VBUS. Its 6 V standoff avoids normal 5.5 V operation; its specified surge clamp is below the LDO/eFuse absolute input limits, subject to layout overshoot. It does not make a sustained wrong-voltage supply safe. Add **two TI TPD1E05U06DYAR (SOD-523)**, one per CC pin, pin 1 to CC and pin 2 to ground, next to the receptacle; use the already selected USBLC6-2SC6 for D+/D− with its reference connection checked in the USB schematic. These are electrical selections; assembly stock has not been checked in this pass. [Littelfuse SMF ratings](https://www.littelfuse.com/~/media/electronics/datasheets/tvs_diodes/littelfuse_tvs_diode_smf_datasheet.pdf.pdf), [TI CC-line ESD guidance](https://www.ti.com/lit/an/slvaf82/slvaf82.pdf), [ESD diode pinout](https://www.ti.com/lit/ds/symlink/tpd1e05u06.pdf).

Master pot: **10 kΩ linear**, endpoints to standby 3.3 V/GND; wiper through **1 kΩ** to G0 PA0, **100 nF** at the ADC. This matches the ADC reference and adds approximately 0.33 mA standby load. Calibrate the filtered reading and leave audio muted until a valid setting is received.

## State and domain rules

1. **Attached/OFF:** G0 initializes CC, main disabled; rocker has 10 kΩ standby pull-up and closes to ground. Debounce 20 ms. Rear LED: **PB13 → 1 kΩ → red LED anode; cathode → GND**, approximately 1 mA; steady red for insufficient source current, slow red blink for rejected voltage or a latched hardware fault; dark when OFF.
2. **Start:** require 3 A attachment, accepted voltage and 100 ms stable status. Enable main; allow 100 ms for AUXOFF/3.3 V readiness. Keep outputs muted until H743 reports audio and storage ready; boot timeout 2 s.
3. **Normal OFF:** send shutdown request; H743 stops writes and acknowledges after completion and mute. Wait up to **2 s**, then cut main. Timeout may lose pending changes; storage must remain recoverable.
4. **Detach, current downgrade, eFuse fault or undervoltage:** disable main immediately, latch fault until rocker OFF then ON or cable reconnect. No promised orderly save after lost power. Do not wait two seconds when the source is no longer sufficient. Use G0 watchdog; reset disables main.

No standby pull-ups into main-only peripherals. G0→H743 UART uses open-drain AF and **4.7 kΩ to main 3.3 V**; verify rise time at the chosen baud/cable capacitance. H743→G0 is input without standby pull-up. Release both lines before cutoff. OLED I²C is separate from CC I²C and pulls up only to main. Debug supplies are voltage references, never power inputs; probe reset/UART must not energize an off rail. For VBUS sensing use 330 kΩ / 100 kΩ (top/bottom, 0.1%) and 10 nF at the ADC: 5.5 V becomes 1.279 V, and a 10.3 V clamp pulse becomes 2.395 V. Main-rail sensing uses 100 kΩ / 100 kΩ and 10 nF. Use VDDA/VREFINT calibration, long ADC sampling and divider/leakage tolerance in thresholds; verify total referred-to-input error ≤25 mV over the intended temperature range. Below this accuracy, widen shutdown margins rather than relying on nominal readings. The 4.70 V running threshold allows 25 mV sensing error, 128 mV eFuse drop (45 mΩ maximum × 2.85 A) and a 20 mV copper-drop allocation while keeping the AHCT LED buffer above its 4.5 V recommended minimum. The 4.35 V buck-input assumption in the budget is deliberately conservative, not permission to operate the 5 V branch that low. Check power-off injection current against the exact G0 pin specification before schematic release; the dividers are not isolation.

Release checks: USB attach/inrush/suspend current, both cable orientations, advertisement downgrade, short circuit and auto-retry capture, low-voltage trip, rapid rocker cycling, main-off leakage/backfeed, standby dropout/thermal behavior, and simultaneous USB/audio/LED load. No measured prototype or completed ERC/PCB review is claimed.
