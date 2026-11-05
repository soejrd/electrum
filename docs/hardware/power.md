# Power

30 October 2026 · [Hardware overview](../../hardware.md)

## Supply and switching

- **Input:** one USB-C port for 5 V power and USB data. Require a source advertising **3 A**; no USB-PD voltage negotiation.
- **Switch:** the on-carrier rear slide switch **SW29** (SK12D07VG5) cuts VBUS to all instrument circuitry. Use a ≥3 A DC-rated switch, wiring and PCB paths; the earlier external-switch harness J3 is retired on this board. See [power connections](power-connections.md#rear-switch--sw29).
- **Saving:** explicit save before switching off. No standby rail, automatic shutdown save, battery, relay or hold-up supply.
- **Compatibility:** default-current and 1.5 A sources are refused. Computer connection requires a data-capable USB-C source or powered hub advertising 5 V / 3 A.

## Rails and selected parts

```text
USB-C -> input protection -> rear switch
                               |-> TLV70433 -> 3V3_PANEL: G0, OLED, CC, controls/interfaces
                               |-> TPS259470A -> 5V_MAIN: Seed micro-USB VBUS, LEDs/buffer, PAM8908
CC1/CC2 -> TUSB320LAI -> G0
```

| Part | LCSC code | Purpose |
| --- | --- | --- |
| TUSB320LAIRWBR | C132554 | Detect USB-C attachment and advertised current |
| TPS259470ARPWR | C3662799 | Main-load protection, reverse-current blocking and controlled startup |
| TLV70433DBVRM3 | C21869455 | 3.3 V panel supply, rated 150 mA; TI's newer-die revision of TLV70433DBVR |

Seed uses its onboard regulation. Common ground connects all branches; do not join Seed's 3.3 V outputs to 3V3_PANEL. The previous carrier buck and inductor are removed. Refresh assembly stock/prices before BOM release.

## Current budget

These are **design allocations at the 5 V input**, not measured or guaranteed maximum currents.

| Load | Allocation |
| --- | ---: |
| Seed, including onboard codec, memory and regulation | 500 mA |
| 26 WS2812B-2020-V6 LEDs and buffer | 1,120 mA |
| PAM8908 headphone amplifier | 150 mA |
| Panel regulator input: G0 30 mA, OLED 50 mA, CC/interfaces 20 mA | 100 mA |
| Operating margin | 150 mA |
| **Total** | **2,100 mA / 10.5 W** |

LED estimate: `26 × 3 × 12 mA ≈ 936 mA`, plus allowance. Headphone allocation includes output-drive and charge-pump losses; typical idle current is 4 mA. Confirm actual Seed and panel loads during bring-up.

At the panel's 100 mA allocation, regulator dissipation is **0.22 W at 5.5 V input**. Provide suitable copper and check temperature. If the panel exceeds its allocation, revise the regulator/budget.

## Startup behavior

1. Rear switch powers G0 and CC detection; main eFuse defaults OFF. Keep startup load below 50 mA, OLED asleep and LEDs unpowered.
2. G0 accepts an ordinary attachment advertising 3 A and input voltage within 4.80–5.15 V, then enables main power. Otherwise show the existing red indicator.
3. Start LEDs/OLED after ramp; enable headphones after codec output settles.
4. Disable main on lost current permission, panel reset, or input below 4.70 V / above 5.20 V. Account for ADC error. Rear switch always removes power directly.

This startup sequence runs only while the switch is ON; it is not a standby or shutdown system.

Pin-by-pin wiring and voltage-sense circuits: [Power connections](power-connections.md).

## Circuit baseline

| Circuit | Starting values / connections |
| --- | --- |
| TUSB320LAI | Sink-only PORT low; ADDR low, I²C 0x47; EN_N low. Internal Rd: no extra CC pull-down pair. VBUS_DET through 900 kΩ; 4.7 kΩ I²C and 10 kΩ interrupt pull-ups to 3V3_PANEL; 100 nF bypass. Read **detected current** status. |
| TLV70433 | IN from switched input; OUT to 3V3_PANEL. 100 nF input, 2.2 µF output with ≥1 µF effective capacitance. |
| eFuse enable | G0 PB12 through 1 kΩ; 100 kΩ EN pull-down. FLT to G0 with 10 kΩ pull-up to 3V3_PANEL. AUXOFF unused; ITIMER open. |
| eFuse current limit | ILM **1.40 kΩ, 1%**: nominal 2.381 A; calculated tolerance range **2.122–2.646 A**. Upper limit + 100 mA panel + 50 mA reserve ≈2.796 A, below 3 A. Downstream operating allocation is 2.0 A. Short-circuit transients can exceed the steady limit. |
| eFuse ramp | dVdt **10 nF**: typical 25 ms to 5 V. Start with ≤1,000 µF equivalent downstream input capacitance, approximately 200 mA charging current. LED 470 µF reservoir goes downstream. |
| eFuse overvoltage | OVLO divider **34.0 kΩ / 10.0 kΩ, 0.1%**: nominal 5.28 V rising; calculated 5.194–5.393 V. Intentionally narrower than the full USB-C voltage range. Disconnects rather than clamps; check overshoot. |
| Connector protection | SMF6.0A VBUS TVS, TPD1E05U06 on each CC line, USBLC6-2SC6 on data; confirm ratings and placement in schematic review. Keep direct-port capacitance within USB limits; bulk belongs after the eFuse. |

Use the exact variants and manufacturer pinouts: [TUSB320LAI](https://www.ti.com/lit/ds/symlink/tusb320lai.pdf), [TPS25947](https://www.ti.com/lit/ds/symlink/tps25947.pdf), [TLV704](https://www.ti.com/lit/ds/symlink/tlv704.pdf), [PAM8908](https://www.diodes.com/datasheet/download/PAM8908.pdf). Firmware voltage checks do not provide a precision hardware undervoltage cutoff.

## Schematic and bring-up checks

- Complete pin-to-pin schematic, protection ratings, capacitor derating and BOM stock checks.
- Feed Seed through micro-USB VBUS from 5V_MAIN; leave header VIN pin 39 NC. The [USB interconnect](io.md) must not bypass the switch/eFuse; disconnect separate service cables during normal operation.
- Use 3V3_PANEL for control/pot pull-ups; prevent panel-to-Seed signal injection while main power is disabled.
- Measure load, voltage drop, ramp/inrush, regulator temperature, fault response and switch-off audio transients.

**Status:** architecture and calculation baseline selected; schematic entry and physical validation remain.
