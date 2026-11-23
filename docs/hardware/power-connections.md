# Power connections

30 October 2026 · [Budget and operation](power.md) · Physical IC pin numbers below.

## Net names

| Net | Meaning |
| --- | --- |
| VBUS_PORT | USB-C VBUS; TVS and USB data ESD rail reference; directly connected to PWR_IN |
| PWR_IN | Same electrical node as VBUS_PORT; panel regulator and eFuse input |
| 5V_MAIN | eFuse output; Seed micro-USB power, LEDs/buffer, headphone amp |
| 3V3_PANEL | TLV704 output; G0, OLED, CC, pot and MIDI OUT source |
| 3V3_SEED | Seed physical pin 38 output; UART/MIDI receiver pull-ups only |
| GND | Common ground; never switched |

Do not join 3V3_PANEL and 3V3_SEED. Seed VIN pin 39 is NC. No second normal power feed.

## Direct input connection

Owner decision, 19 November 2026: omit **SW29** and directly connect **VBUS_PORT to PWR_IN**. The owner reports the schematic and PCB edits complete; final-file consistency was subsequently owner-confirmed complete the same day. No fresh agent CAD readback, ERC, DRC or export reconciliation was performed for this documentation update. The earlier J3 harness remains retired. SW29 is absent from the selected BOM and assembly requirements.

This is one continuous copper power path, sized for the documented 3 A envelope; no switch, jumper component or extra control wire is required. The two names describe the same electrical node; reconcile the resulting CAD net name in refreshed exports. Retain all connector protection and feed U2 IN and U4 IN from this node. **5V_MAIN remains exclusively after the eFuse**, including Seed micro-USB VBUS. The `VBUS` and `PWR_IN` probes now measure the same supply; see [PCB probe points](controller.md#pcb-probe-points).

The existing PB12 → 1 kΩ → eFuse EN/UVLO connection and 100 kΩ EN pull-down provide main-power control. The existing encoder inputs and panel UART provide wake input and shutdown coordination. No additional schematic parts are specified for [software standby](power.md#software-standby-and-wake); 3V3_PANEL stays powered while USB is attached.

## TUSB320LAIRWBR — X2QFN-12

| Pin | Connection |
| --- | --- |
| 1 CC1 / 2 CC2 | Respective USB-C CC pins; each has TPD1E05U06 ESD to GND near connector |
| 3 PORT | GND: sink only |
| 4 VBUS_DET | PWR_IN through 900 kΩ, 1% |
| 5 ADDR | GND: I²C address 0x47 |
| 6 INT_N | G0 PF1; 10 kΩ pull-up to 3V3_PANEL |
| 7 SDA | G0 PB11; 4.7 kΩ pull-up to 3V3_PANEL |
| 8 SCL | G0 PB10; 4.7 kΩ pull-up to 3V3_PANEL |
| 9 ID | NC |
| 10 GND / 11 EN_N | GND |
| 12 VDD | 3V3_PANEL; local 100 nF to GND |

Internal Rd works with VDD off, allowing initial USB-C attachment; do not add external CC pull-downs. Pull-ups share VDD and must not precede it. Follow the package landing pattern and ≤25 ms VDD ramp requirement.

## TLV70433DBVRM3 (TLV70433DBVR) — SOT-23-5

| Pin | Connection |
| --- | --- |
| 1 GND | GND |
| 2 IN | PWR_IN; local 100 nF, 25 V to GND |
| 3 OUT | 3V3_PANEL; 2.2 µF ceramic to GND, ≥1 µF effective |
| 4 / 5 NC | NC |

Output capacitor ≥10 V; all regulator capacitors X5R/X7R. Allow copper for the 0.22 W design dissipation. Keep within the 100 mA panel allocation.

Selected part is **C21869455 (TLV70433DBVRM3)**, TI's newer-die revision of the same TLV704; the previous C94917 was unobtainable at JLCPCB (stock 2, 105-piece minimum, not pre-orderable). Package, pinout and the 850 mV typical dropout at 100 mA are unchanged, and PWR_IN ≥4.70 V leaves ≥1.40 V headroom at the 100 mA allocation, so the revision does not alter this circuit. Dropout differs between TLV704 die revisions, so confirm it on the fitted part during bring-up.

## TPS259470ARPWR — RPW QFN-10

| Pin | Connection |
| --- | --- |
| 1 EN/UVLO | G0 PB12 through 1 kΩ; 100 kΩ to GND |
| 2 OVLO | 34.0 kΩ from PWR_IN, 10.0 kΩ to GND; both 0.1% |
| 3 AUXOFF | NC |
| 4 FLT | G0 PF0; 10 kΩ pull-up to 3V3_PANEL |
| 5 IN | PWR_IN; local 100 nF, 25 V to GND |
| 6 OUT | 5V_MAIN; local 1 µF, 10 V ceramic to GND, plus branch bypass/bulk |
| 7 dVdt | 10 nF, 5%, stable dielectric, 25 V to GND |
| 8 GND | GND; exact TI RPW land pattern |
| 9 ILM | 1.40 kΩ, 1% to GND |
| 10 ITIMER | NC |

Main bulk remains downstream. Default main OFF is enforced by the EN pull-down. Calculations and accepted voltage window are in power.md.

## Sensing and status

| Signal | Circuit |
| --- | --- |
| G0 PA1, VBUS_SENSE | PWR_IN → 330 kΩ → PA1; 100 kΩ PA1-to-GND; both 0.1%; 10 nF PA1-to-GND |
| G0 PA4, SEED3V3_SENSE | 3V3_SEED → 100 kΩ → PA4; 100 kΩ PA4-to-GND; both 0.1%; 10 nF PA4-to-GND |
| G0 PB13, POWER_RED | PB13 → 1 kΩ → red LED anode; cathode GND; low=off |

VBUS scaling is 100/430: 5.5 V becomes 1.279 V; firmware conversion is ADC voltage ×4.3. Seed scaling is 1/2: 3.3 V becomes 1.65 V. Use analogue mode, long ADC sampling, VREFINT supply calibration and a settling delay. Nominal RC time constants are 0.77 ms and 0.50 ms. Include ADC/reference/leakage errors when implementing power thresholds; resistor precision alone does not establish total accuracy.

3V3_SEED sensing confirms the module rail rose; it is not a boot-ready handshake. A separate programming supply is a service-only condition: disconnect normal pigtail/service feeds as appropriate before probing, and avoid injection into an unpowered panel.

Four additional internal PCB indicators are specified in [LED circuits](leds.md#internal-pcb-status-indicators--14-november-2026): passive 3V3_PANEL and 5V_MAIN indicators plus PB14/PB15 firmware status outputs. Each is a separate resistor/LED branch to GND; no rail interconnection. Pending CAD entry.

## Sequencing connections

| Signal | Before main power / reset |
| --- | --- |
| G0 PB12 eFuse EN | Low; only assert after source/voltage acceptance |
| G0 PA8 LED data | Low; 100 kΩ buffer-input pull-down; no timer activity until 5V_MAIN valid |
| G0 PA2 panel TX | Open-drain; 4.7 kΩ pull-up to 3V3_SEED, not panel supply |
| Seed PB6 TX → G0 PA3 RX | No panel-side pull-up; park G0 RX without pull-up while Seed is off |
| PAM8908 G0/G1 gain straps | G0 to **5V_MAIN**, G1 to GND; no panel-rail injection while amp is off |
| Seed D7 headphone EN | 100 kΩ pull-down at amp; enable after codec settles |

On commanded main disable, follow the [shutdown sequence](power.md#software-standby-and-wake): first mute audio/disable headphones, stop LED timer/data and release panel TX, then drive PB12 low. Keep PA8 low and G0 RX free of pull-ups throughout standby. No shutdown delay is available on USB removal. Keep UART/control traces short; confirm rail decay and powered/unpowered pin behavior during bring-up.

Sources checked: [TUSB320LAI pin table/dead-battery behavior](https://www.ti.com/lit/ds/symlink/tusb320lai.pdf), [TPS25947 RPW pin table](https://www.ti.com/lit/ds/symlink/tps25947.pdf), [TLV704 DBV pin table](https://www.ti.com/lit/ds/symlink/tlv704.pdf).
