# Power and shutdown

[Hardware overview](../../hardware.md) · Direction selected 26 October 2026.

## One USB-C port

Use **one USB-C receptacle for 5 V power and USB audio/MIDI**. The instrument is a power sink and USB device. A suitable computer/hub supplies power and data; a charger/powerbank supplies standalone power. No onboard battery charging or UPS.

Design around **5 V / 3 A available from the source** (15 W input capacity, not measured consumption). USB-C advertises 3 A through CC without USB PD; the source must actually advertise it. A high charger wattage or USB-C connector alone does not establish this capability. Baseline policy: reject default-current/1.5 A sources with a **rear red insufficient-power LED**, keeping the main instrument off. A lower-current mode can be added only after a measured budget justifies it.

The owner accepts requiring a suitable source. A powered hub/dock is useful only if its downstream device port supplies the required current; laptop charging wattage does not prove this. With one port, an internal powerbank and computer cannot be attached directly at the same time. Connecting a computer replaces the bank connection; use an appropriate powered hub for data plus external power.

## Circuit topology

```text
USB-C VBUS → input protection → +5V_IN
                                 ├─ TLV70433 standby LDO → G0B1 + CC detection
                                 │                            + rear red LED
                                 └─ TPS259470A eFuse → +5V_MAIN
                                      ├─ LED branch + AHCT buffer
                                      ├─ AP63203 3.3 V buck → H743 / memory / USB PHY
                                      └─ filtered buck branch → AIC3204 internal LDOs

USB-C CC1/CC2 → sink CC controller → source-current status → G0B1
USB-C D+/D−  → low-capacitance ESD → USB3300 → ULPI → H743
```

## Power parts and budget

Use **four power/control ICs** as the schematic baseline:

| Part | Function |
| --- | --- |
| TUSB320LAIRWBR — C132554 | CC source-current detection; sink/UFP only, internal Rd |
| TPS259470ARPWR — C3662799 | Main enable, protection, reverse-current blocking and controlled inrush in one eFuse |
| AP63203WU-7 — C780769 | Fixed 3.3 V / 2 A main buck |
| TI TLV70433DBVR — C94917 | Small 3.3 V / 150 mA standby supply |

All four have JLCPCB assembly stock at the dated check; CC controller requires Standard PCBA. See [power budget and sources](power-budget.md) for inventory, primary evidence and electrical caveats. Part selection does not freeze peripheral component values or establish a validated schematic.

Provisional allocation: **1.30 A main 3.3 V**, **1.10 A LEDs**, **80 mA standby input** and **50 mA extra input allowance**. At 85% assumed buck efficiency and 4.35 V at the buck input, this is about **2.4 A USB input**, leaving margin under 3 A. These are design allocations, not measured peaks. Enforce/test LED brightness limits; the old 2 A LED reservation is replaced by this combined budget.

The TLV704 sits upstream of the main eFuse and tolerates a wider input than low-voltage-only LDOs. Keep its input protection and total directly attached USB capacitance within the port design requirements. Put the 470 µF LED reservoir and main capacitors **behind** controlled startup. Select eFuse threshold/timing components so worst-case current plus standby stays below the source limit, and verify dropout at low input. Keep startup/default/suspend current within the applicable USB limits; OLED/RGB stay off for rejected sources.

For a lean first build, feed AIC3204 through a separately routed/filtered 3.3 V branch and use its internal analogue/digital LDOs; USB3300 also has its own internal 1.8 V regulation. No separate external 1.8 V rail, audio LDO, relay bank, supervisor MCU, PD controller or second power switch is selected. Validate audio noise/headphone loading; add an external quiet supply only if needed. [Codec supply guidance](https://www.ti.com/lit/ds/symlink/tlv320aic3204.pdf), [USB3300](https://www.microchip.com/en-us/product/USB3300).

## Rocker and startup/shutdown

G0B1 remains on a small standby rail while a source is attached. Main switch enable defaults **off** through hardware biasing. Rocker ON plus an attached 3 A source allows controlled main startup. Hold codec muted and outputs silent until rails, clocks and master-pot state are valid.

Rocker OFF requests H743 to finish/abort storage safely and ramp/mute audio, then acknowledge readiness; G0B1 disables main power. Timeout/forced-off policy and power sequencing remain to define. Firmware acknowledgement must mean I/O has completed, not merely that a command was received. No Linux safe-to-cut signal is involved.

Monitor detach/current-advertisement changes and power faults during use, not only at boot. Hardware protection and power-loss-safe storage must handle abrupt loss; no guaranteed orderly save is possible after unplugging without hold-up energy. Prevent panel UART/debug/control signals from backfeeding the unpowered main domain. Red indicates insufficient source while ON is requested; an adequately powered OFF state stays dark.

## Before ordering

Refine the allocations with the selected memory and actual display load; calculate eFuse thresholds/timing, buck inductor/capacitors, LDO dropout/thermal limits, current-status interface and interconnect. Test both cable orientations, 3 A / 1.5 A / default sources, weak cables, standby/suspend current, inrush, rapid switching, rail noise, powerbank auto-off, hard unplug and simultaneous audio/USB/LED load.

References: [TI USB-C power overview](https://www.ti.com/lit/SLYY228), [USB interface](io.md), [audio](audio.md). This is a circuit architecture, not a finished schematic or a verified 3 A operating result.
