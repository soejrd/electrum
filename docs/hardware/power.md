# Power

30 October 2026 · [Hardware overview](../../hardware.md)

## Supply and switching

- **Input:** one USB-C port for 5 V power and USB data. Require a source advertising **3 A**; no USB-PD voltage negotiation.
- **Input path:** SW29 is omitted; VBUS_PORT connects directly to PWR_IN. Retain connector protection and the main eFuse. Size wiring and PCB paths for the 3 A envelope. See [power connections](power-connections.md#direct-input-connection).
- **Off behavior:** menu-controlled software standby disables 5V_MAIN through the existing G0-controlled eFuse. 3V3_PANEL remains powered while USB is attached. Unplug USB for complete power removal.
- **Saving:** explicit saves; finish any in-progress save before commanded standby. No automatic shutdown save, battery, relay or hold-up supply. USB removal can interrupt a save.
- **Compatibility:** default-current and 1.5 A sources are refused. Computer connection requires a data-capable USB-C source or powered hub advertising 5 V / 3 A.

## Rails and selected parts

```text
USB-C -> input protection -> VBUS_PORT = PWR_IN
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
| 26 SK6805-EC20 LEDs and buffer | 1,120 mA |
| PAM8908 headphone amplifier | 150 mA |
| Panel regulator input: G0 30 mA, OLED 50 mA, CC/interfaces 20 mA | 100 mA |
| Operating margin | 150 mA |
| **Total** | **2,100 mA / 10.5 W** |

LED selection updated 26 November 2026 to SK6805-EC20 / C2890036. The [selected datasheet and calculation](leds.md#power-and-brightness) give a typical full-white estimate of `26 × (3 × 5 + 0.5) mA ≈ 403 mA`, before buffer current. Retain the 1,120 mA LED/buffer allocation and 2,100 mA overall budget; no reduction in power-path capacity is specified. Headphone allocation includes output-drive and charge-pump losses; typical idle current is 4 mA. Confirm actual Seed and panel loads during bring-up.

The four [internal PCB service LEDs](leds.md#internal-pcb-status-indicators--14-november-2026), added to the circuit specification on 14 November, add approximately 2.6 mA to the panel rail with both firmware LEDs continuously on and 0.9 mA to 5V_MAIN. Retain the 100 mA panel and 2,100 mA overall allocations; these small loads must fit within them. During initial source admission only the passive panel indicator needs to be on (approximately 0.8 mA); include it when verifying the <50 mA startup target. These currents are estimates pending fitted-part measurements.

At the panel's 100 mA allocation, regulator dissipation is **0.22 W at 5.5 V input**. Provide suitable copper and check temperature. If the panel exceeds its allocation, revise the regulator/budget.

## Startup behavior

1. USB attachment powers G0 and CC detection; main eFuse defaults OFF. Keep startup load below 50 mA, OLED asleep and LEDs unpowered.
2. G0 accepts an ordinary attachment advertising 3 A and input voltage within 4.80–5.15 V, then enables main power. Otherwise show the existing red indicator.
3. Start LEDs/OLED after ramp; enable headphones after codec output settles.
4. Disable main on lost current permission, panel reset, or input below 4.70 V / above 5.20 V. Account for ADC error. USB removal cuts power directly.

USB attachment retains automatic startup after source acceptance. A commanded standby must latch in G0 firmware so the normal source-admission loop does not immediately re-enable main power.

## Software standby and wake

Selected 19 November 2026; firmware and bench behavior remain unimplemented/unvalidated. No additional schematic components are required by the documented circuit.

1. An encoder press on the menu's Turn off action requests standby. Coordinate G0 and Seed over their existing UART; stop playback, finish any in-progress explicit save, ramp audio to silence and drive Seed D7 headphone EN low. Seed acknowledges readiness before G0 removes main power; a missing acknowledgement must not be treated as a completed save.
2. G0 stops LED timer/DMA and holds PA8 low, releases its open-drain UART TX, and disables RX pull-ups. G0 drives PB12 low to disable the eFuse. Seed, RGB LEDs/buffer, headphone amp and MIDI IN receiver lose main power as the rail decays. Do not assume instantaneous discharge.
3. G0 puts the OLED into display-off/sleep and turns off firmware status LEDs. The G0, OLED supply, USB-C detector, controls, MIDI OUT source and passive panel-power indicator remain on 3V3_PANEL. Keep MIDI OUT's MOSFET off through its existing gate pull-down. Standby current is not specified until measured.
4. Keep G0 servicing the selected encoder push (scan the matrix if that encoder uses it), with debounce and release-before-rearm to avoid waking on the shutdown press. Deep MCU sleep is not required; do not choose a sleep mode that loses the selected wake input.
5. A new encoder press clears commanded standby and repeats USB-C current/voltage acceptance before enabling PB12. Wait for rail rise and Seed communication, then restore OLED/LEDs and the normal silent-start headphone/audio sequence.

Standby disconnects the Seed USB device from the host; wake requires re-enumeration. Unplug/replug USB is the recovery method if panel firmware hangs. No zero-current off or retained standby state across loss of panel power is promised. The existing EN pull-down keeps main off during G0 reset; reset then follows normal startup.

Pin-by-pin wiring and voltage-sense circuits: [Power connections](power-connections.md).

## Circuit baseline

| Circuit | Starting values / connections |
| --- | --- |
| TUSB320LAI | Sink-only PORT low; ADDR low, I²C 0x47; EN_N low. Internal Rd: no extra CC pull-down pair. VBUS_DET through 900 kΩ; 4.7 kΩ I²C and 10 kΩ interrupt pull-ups to 3V3_PANEL; 100 nF bypass. Read **detected current** status. |
| TLV70433 | IN from PWR_IN, directly connected to VBUS_PORT; OUT to 3V3_PANEL. 100 nF input, 2.2 µF output with ≥1 µF effective capacitance. |
| eFuse enable | G0 PB12 through 1 kΩ; 100 kΩ EN pull-down. FLT to G0 with 10 kΩ pull-up to 3V3_PANEL. AUXOFF unused; ITIMER open. |
| eFuse current limit | ILM **1.40 kΩ, 1%**: nominal 2.381 A; calculated tolerance range **2.122–2.646 A**. Upper limit + 100 mA panel + 50 mA reserve ≈2.796 A, below 3 A. Downstream operating allocation is 2.0 A. Short-circuit transients can exceed the steady limit. |
| eFuse ramp | dVdt **10 nF**: typical 25 ms to 5 V. Start with ≤1,000 µF equivalent downstream input capacitance, approximately 200 mA charging current. LED 470 µF reservoir goes downstream. |
| eFuse overvoltage | OVLO divider **34.0 kΩ / 10.0 kΩ, 0.1%**: nominal 5.28 V rising; calculated 5.194–5.393 V. Intentionally narrower than the full USB-C voltage range. Disconnects rather than clamps; check overshoot. |
| Connector protection | SMF6.0A VBUS TVS, TPD1E05U06 on each CC line, USBLC6-2SC6 on data; confirm ratings and placement in schematic review. Keep direct-port capacitance within USB limits; bulk belongs after the eFuse. |

Use the exact variants and manufacturer pinouts: [TUSB320LAI](https://www.ti.com/lit/ds/symlink/tusb320lai.pdf), [TPS25947](https://www.ti.com/lit/ds/symlink/tps25947.pdf), [TLV704](https://www.ti.com/lit/ds/symlink/tlv704.pdf), [PAM8908](https://www.diodes.com/datasheet/download/PAM8908.pdf). Firmware voltage checks do not provide a precision hardware undervoltage cutoff.

## Schematic and bring-up checks

- Complete pin-to-pin schematic, protection ratings, capacitor derating and BOM stock checks.
- Feed Seed through micro-USB VBUS from 5V_MAIN; leave header VIN pin 39 NC. The [USB interconnect](io.md) must not bypass the eFuse; disconnect separate service cables during normal operation.
- Use 3V3_PANEL for control/pot pull-ups; prevent panel-to-Seed signal injection while main power is disabled.
- Measure load, voltage drop, ramp/inrush, regulator temperature, fault response and power-off audio transients. Verify standby rail decay, absence of back-power through UART/LED/USB signals, standby current, encoder wake, USB re-enumeration and reset/recovery behavior.

**Status:** architecture and calculation baseline selected. Owner reports SW29 removal and the direct input connection applied to schematic and PCB on 19 November 2026; this update checks documentation consistency only. Final-file consistency and the power-trace/via review are owner-confirmed complete on 19 November; see the [release result](tasks/pcb/06-check-release.md#result). Standby firmware and physical validation remain.
