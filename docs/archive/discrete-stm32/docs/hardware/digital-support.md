# MCU, memory and USB support

> **Superseded architecture — 30 October 2026.** Discrete H743/SDRAM/NOR/USB3300/clock support below is superseded by the Seed module. Do not copy its MCU pads or ULPI nets onto the carrier. Retain/review G0, debug, LED and domain-crossing guidance against the new supply tree. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

26 October 2026 · [Pin/clock allocation](pin-clock-plan.md) · [Power circuit](power-circuit.md)

Schematic-entry baseline; component placement, ERC and electrical measurements remain required. All digital interfaces below use the switched main domain except G0B1 and its CC/status connections.

## MCU and memory basics

- **H743:** use the internal LDO supply configuration. Connect every VDD/VSS pair, with **100 nF per VDD** and **4.7 µF minimum effective package bulk**. Fit **2.2 µF, ±20%, ESR <100 mΩ at each VCAP**, following ST's connected-VCAP layout; these outputs must not power other devices. VDDA/VREF+ use main 3.3 V with **100 nF + 1 µF** local decoupling; disable internal VREFBUF when externally tying VREF+. Connect VBAT to main 3.3 V with 100 nF, PDR_ON high, BOOT0 low through 10 kΩ. VDD33_USB also needs its specified 100 nF + 1 µF even though data uses ULPI. Check every special supply pad against the exact LQFP176 symbol. [ST AN4938, supply scheme](https://www.st.com/resource/en/application_note/an4938-getting-started-with-stm32h74xig-and-stm32h75xig-hardware-development-stmicroelectronics.pdf).
- **G0B1:** LQFP64 pad **8 VDD/VDDA** uses standby 3.3 V, with 100 nF + 4.7 µF; pad **9 VSS/VSSA** goes to ground. Pad **7 VREF+** uses standby 3.3 V with 100 nF + 1 µF; disable VREFBUF. Pad **6 VBAT** uses standby 3.3 V + 100 nF. No external reference, crystal or backup battery. Preserve NRST and SWD; BOOT0/SWCLK behavior is configured through option bytes. [ST G0B1 datasheet](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf).
- **Both resets:** provide 10 kΩ pull-up to the respective target rail, 100 nF to ground, and accessible reset/SWD/GND/target-voltage pads. Debug target voltage is a reference, not a power input. Do not tie the two reset or supply nets together.
- **SDRAM:** main 3.3 V on all VDD/VDDQ, ground on VSS/VSSQ; 100 nF at each supply pair plus 4.7 µF local bulk. Fit 10 kΩ pull-ups on **CKE, CS#, LDQM and UDQM**; keep commands inhibited during reset. Initialize with DQM/CKE high and stable clocks for the manufacturer’s initial 200 µs pause. Reserve a source-side **22 Ω** clock resistor; start other FMC connections direct and qualify edge quality at the actual routing lengths. No DDR termination rail is needed. Geometry, refresh and FMC timing follow the selected part in [memory](memory.md).
- **NOR:** main 3.3 V with 100 nF + 1 µF locally. Fit **10 kΩ pull-ups** on CS#, IO2/WP# and IO3/HOLD#/RESET# as applicable to the selected device's pin functions; these remain active QSPI signals, not hard rail ties. Reserve source-side 22 Ω CLK damping. Start conservatively and test all addresses before increasing bus speed. [Selected NOR sources](memory.md).

Keep a continuous ground plane and short local capacitor returns. Avoid fast memory/ULPI routes across plane breaks or board connectors. Damping values are starting values, not a substitute for signal-integrity review.

## USB3300-EZK, QFN-32

| PHY pins | Connection |
| --- | --- |
| 6, 16, 25, 30 VDD3.3; 31 REG_EN | Main 3.3 V; 100 nF at each supply, REG_EN high |
| 15 and 26 VDD1.8 | Connect together; 100 nF at 15 and 4.7 µF low-ESR at 26 |
| 29 VDDA1.8 | Separate **4.7 µF + 100 nF** to ground; **do not join** to digital 1.8 V |
| 1, 2 and exposed pad | Ground plane, via array under pad |
| 32 RBIAS | **12.0 kΩ, 1%** to ground |
| 28 XI / 27 XO | Shared 24 MHz oscillator / leave XO unconnected |
| 9 RESET | H743 PG11; **10 kΩ to main 3.3 V**, active **high** |
| 7 DP / 8 DM | Protected USB data pair |
| 3 CPEN; 5 ID; 10 EXTVBUS | Unconnected in peripheral-only baseline |
| 11–14 and 17–24 | NXT/DIR/STP/CLKOUT and data bus per [pin map](pin-map.csv) |

The 1.8 V outputs supply only the PHY. Use capacitors whose effective value meets Microchip's 4.7 µF ±20% stability requirement. Keep STP high and data tri-stated until the H743 ULPI controller is ready; preserve the PHY's startup protection. A GPIO RESET does not reset every ULPI register; power cycling or explicit initialization handles that.

**VBUS sense:** +5V_MAIN → **3.3 kΩ, 1%** → pin 4, with **10 kΩ, 1%** and **100 nF** from pin 4 to ground. Including the specified 40–100 kΩ internal input impedance, sense remains above the **2.0 V maximum SessVld threshold** at 4.35 V input, while remaining below 5.25 V even at the calculated eFuse OVLO upper trip. Firmware uses **SessVld**, not VbusVld, since the divider deliberately scales the voltage. Disable host drive, SRP, VBUS charge/discharge and OTG functions. Sensing the switched rail prevents a powered-down instrument from announcing a USB attachment. Verify discharge/detach timing with actual output capacitance.

Primary source: [Microchip DS00001783C, pin table, §§6.1.9, 6.4–7 and tables 5-6/7-1](https://ww1.microchip.com/downloads/aemDocuments/documents/UNG/ProductDocuments/DataSheets/00001783C.pdf).

## USB-C data, shield and ESD

Join A6/B6 as D+ and A7/B7 as D− immediately beside the receptacle. Route through **USBLC6-2SC6** as a short 90 Ω differential pair: pins **1↔6** carry D+, **3↔4** D−, **2 GND**, **5 raw VBUS**. Use flow-through placement at the connector with a short ground return. The PHY integrates its USB terminations: add no external D+ pull-up or arbitrary data-line series resistors. CC1/CC2 stay separate and use the protection/controller in [power circuit](power-circuit.md). No orientation mux or hub is required. [ST USBLC6-2](https://www.st.com/resource/en/datasheet/usblc6-2.pdf).

Start with **1 µF / 25 V at the receptacle**; account for all directly attached capacitors and tolerance against the USB input-capacitance limit. Main bulk stays behind the controlled eFuse. Join receptacle shield tabs with broad copper; couple shield to board ground through **1 nF / 1 kV**, with a parallel **1 MΩ** bleed and an unpopulated 0 Ω bonding option for EMC evaluation. Mechanical enclosure bonding determines the final shield choice.

Release checks include ESD/clamp coordination, USB eye/routing, warm reset, full off-state leakage, both orientations, source removal, suspend behavior and sustained sixteen-channel capture. Shared-port updates require the custom ULPI bootloader; SWD remains recovery.
