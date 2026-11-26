# Hardware BOM

2 November 2026 · [Wiring index](../../hardware.md)

Quantities are **per instrument**, grouped by circuit. Add all groups; shared values on different rows are separate components. Seed's onboard components are excluded. The tables below are the circuit reference list. For actual selected designators/parts after schematic completion, use the task-4 export and assembly audit below.

Unless stated otherwise: resistors **0603 imperial, 1%, ≥0.1 W**; ceramic capacitors **0603 imperial, X5R/X7R, ≥10 V**, subject to role-specific temperature and effective-capacitance requirements. Larger capacitor packages are acceptable where needed to meet effective capacitance. Generic mechanical parts need the purchased part's footprint/contact numbering; no sourcing search requested.

## JLCPCB Basic / Extended audit

Audited the [current schematic BOM](tasks/schematic/evidence/04_MD-01_bom.csv), not just this reference list: **57 groups / 257 designators**. Excluding owner-installed items leaves **50 JLCPCB groups / 205 instances**, with **42 selected C-codes verified against official records on 2 November 2026**.

| Current selection | Component instances |
| --- | ---: |
| Basic | 148 |
| Extended | 57 |
| No exact C-code assigned | 0 |
| Owner-installed (excluded from JLCPCB totals) | 52 |

[Every exported group, designator and classification](jlc-assembly.md) · [Applied Basic substitutions](jlc-assembly.md#applied-basic-substitutions) · [Applied first-part selections](jlc-assembly.md#applied-first-part-selections). Every JLCPCB-populated row now has a selected part; the only part-less row is the owner-installed Seed module (U5). Classification is not approval of a substitution, and the audit does not certify current assembly stock/service eligibility.

**Historical owner-installed (52), superseded by factory jack assembly below:** CN1–CN5 (3.5 mm jacks), OLED1, ENC01–09, R25 (master pot), all 35 push buttons and U5 (Seed). Keep their symbols/footprints in the project and this complete hardware list; exclude them from JLCPCB assembly BOM/placement. [Assembly policy](sourcing/assembly-policy.json).

[Requirement/substitution review](jlc-assembly.md#requirement--substitution-review) records the reasoning behind each choice. **33 instances across 11 Extended part types are now sourced as Basic**, and **77 instances are first selections** for rows that previously had no catalogue part, so every JLCPCB-populated row is now assigned. Six of those first selections had to stay Extended — the Basic catalogue contains **no 0.1% resistor of any value**, and no 1.4 kΩ or 900 kΩ 0603 part — which adds **$18.42** of one-off feeder fees on Economic PCBA. A 1 MΩ Basic part was considered for the TUSB320 VBUS_DET resistor and rejected: TI requires 900 kΩ on that pin. The **only remaining open sourcing item** is that the four 0.1% values and both odd-value 1% parts are Extended, so reconfirm their stock in the assembly quote.

- Ordinary pull-ups/down and series resistors can use inexpensive Basic **1%** parts; loosening to 5% offers no demonstrated sourcing benefit.
- **X5R or X7R** is permitted for ordinary bypass/bulk and the PAM circuit within its rated temperature/effective-capacitance limits. X5R is not automatically smaller/weaker or electrically equivalent: check bias curves, especially LDO/pump capacitors.
- Retain OVLO/input-voltage sense **0.1%** dividers, MIDI resistor wattage, stable ramp/RF capacitance and USB shield capacitor voltage rating. Conditional relaxations are recorded in the review, not silently applied.
- Keep special-function ICs, addressable LEDs, connectors and protection devices unless an electrically verified Basic alternative is identified.

Refresh with [audit_jlc_bom.py](../../scripts/hardware/audit_jlc_bom.py); the full command and dated evidence links are in the audit. Check the final JLCPCB assembly quote before ordering. The BOM export is regenerated from the schematic rather than hand-edited; the task-4 netlist export stays as that task's connectivity record, and connectivity was verified unchanged by the substitution.

Manual placement: [which part goes next to which IC/pin](pcb-placement.md). This BOM lists values; the placement guide owns physical placement instructions.

## Main parts and modules

| Qty | Part | Package / identifier |
| ---: | --- | --- |
| 1 | Daisy Seed Rev5 | Owner's module; removable headers |
| 1 | STM32G0B1RCT6 | LQFP64; C3034735 |
| 1 | TUSB320LAIRWBR | RWB X2QFN-12; C132554 |
| 1 | TPS259470ARPWR | RPW QFN-10; C3662799 |
| 1 | TLV70433DBVRM3 | SOT-23-5; C21869455 |
| 1 | PAM8908JER | U-QFN3030-16 + exposed pad; C33233 |
| 1 | SN74AHCT1G125DBVR | SOT-23-5; C7484 |
| 1 | H11L1S(TA), Everlight | SMD-6; C78589 |
| 1 | AO3400A | SOT-23; C20917 |
| 26 | OPSCO SK6805-EC20 | LED1–LED26; exact selected 2×2 mm package/pin map; C2890036; [wiring](leds.md) |
| 1 | SSD1309 OLED module | 2.42 inch, 128×64, four-pin I²C, 3.3 V supply |

## Power support

19 November 2026: **SW29 omitted**, with VBUS_PORT directly connected to PWR_IN. No replacement component or extra standby-control parts are required. Owner reports schematic/PCB edits complete; final assembly contents and final-file consistency are owner-confirmed complete the same day. Saved dated exports and counts remain historical evidence; see the [release result](tasks/pcb/06-check-release.md#result).

Wiring: [Power connections](power-connections.md).

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 1 | SMF6.0A TVS | SMF package; VBUS_PORT protection |
| 2 | TPD1E05U06DYAR | SOD-523; CC1/CC2 ESD |
| 1 | 900 kΩ | CC VBUS detection |
| 2 | 4.7 kΩ | CC I²C pull-ups |
| 2 | 10 kΩ | CC interrupt + eFuse fault pull-ups |
| 1 | 1 kΩ | eFuse enable series |
| 1 | 100 kΩ | eFuse enable pull-down |
| 1 | 34.0 kΩ, 0.1% | OVLO upper resistor |
| 1 | 10.0 kΩ, 0.1% | OVLO lower resistor |
| 1 | 1.40 kΩ | eFuse current limit |
| 1 | 330 kΩ, 0.1% | VBUS sense upper resistor |
| 3 | 100 kΩ, 0.1% | VBUS sense lower + Seed sense pair |
| 1 | 1 kΩ | Source-status LED series |
| 1 | Red indicator LED | Generic; match existing panel position |
| 1 | 100 nF | CC supply bypass |
| 2 | 100 nF, ≥25 V | LDO input + eFuse input bypass |
| 1 | 2.2 µF | LDO output; ≥1 µF effective |
| 1 | 1 µF | eFuse output bypass |
| 1 | 10 nF, 5%, ≥25 V | eFuse dVdt; stable dielectric |
| 2 | 10 nF | ADC sense filtering |

## Panel MCU and controls

Wiring: [Controller](controller.md), [controls](controls.md), [matrix map](matrix-map.csv).

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 3 | 100 nF | G0 VDD, VREF+, VBAT bypass |
| 1 | 4.7 µF | G0 supply bulk |
| 1 | 1 µF | G0 reference bypass |
| 1 | 100 nF | G0 reset capacitor |
| 1 | 10 kΩ | G0 reset pull-up |
| 1 | 4.7 kΩ | Panel UART TX pull-up to 3V3_SEED |
| 44 | 1N4148W | SOD-123; C81598; matrix diodes |
| 9 | 10 kΩ | Matrix column pull-ups |
| 19 | 10 kΩ | 18 encoder A/B pull-ups + encoder-9 push pull-up |
| 36 | Momentary tactile switch | Generic mechanical part; existing cap/panel geometry |
| 9 | PEC16-4020F-S0024 encoder | Existing Bourns selection; includes push switch; match exact drawing |
| 1 | B10K linear pot | **9 mm, single-gang**; shaft/knob per fixed panel |
| 1 | 1 kΩ | Pot wiper-to-ADC series |
| 1 | 100 nF | Pot ADC filter |

## LEDs and OLED

Wiring: [LEDs](leds.md), [display](display.md).

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 26 | 100 nF | One per RGB LED |
| 1 | 100 nF | AHCT buffer bypass |
| 1 | 470 µF electrolytic | ≥10 V; LED bulk; match diameter/height and ripple rating |
| 1 | 330 Ω | First LED data series |
| 1 | 100 kΩ | Buffer input pull-down |
| 2 footprints, DNP initially | 2.2 kΩ | OLED I²C pull-ups; populate only if module pull-ups are insufficient |

### Internal PCB status additions — 14 November 2026

Additional to the existing red indicator and RGB chain; [exact wiring and pin assignments](leds.md#internal-pcb-status-indicators--14-november-2026). Included in this circuit reference BOM, **not yet in CAD exports or the historical assembly-audit totals above**. Exact LED MPN/C-code, CAD designators and selected A/K footprint mapping remain for schematic entry/sourcing.

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 2 | Low-current yellow-green LED, 0603 | Nominal Vf 2.1 V; visible near 1 mA; 3V3 PANEL and 5V MAIN |
| 2 | Low-current amber LED, 0603 | Nominal Vf 2.0 V; visible near 1 mA; PANEL RUN and SEED LINK |
| 3 | 1.5 kΩ | 0603, 1%, ≥0.1 W; 3V3 PANEL and two GPIO LED branches |
| 1 | 3.3 kΩ | 0603, 1%, ≥0.1 W; 5V MAIN LED branch |

Package check, 5 November 2026: PCB1_1 uses an **8 mm through-hole, 3.50 mm-pitch footprint for C73**, while its selected catalogue device's default footprint is 6.3 mm SMD. The owner confirmed C73 is suitable for the current layout, closing the placement fit check. Retain the actual through-hole CAD geometry; the final supplier/assembly BOM must identify the owner-confirmed fitted part rather than infer its package from the catalogue default.

## Audio support

Wiring: [Audio](audio.md). Do not duplicate Seed's onboard coupling or output resistors.

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 2 | 10 kΩ | Mono line-input divider |
| 1 | 220 pF C0G | ≥25 V; input RF filter |
| 5 | PESD5V0S1BA | Bidirectional, Nexperia SOD-323; audio-jack ESD |
| 4 | 1 µF non-polar ceramic | PAM inputs, including two AC-grounded inputs |
| 4 | 2.2 µF ceramic | Flying cap, positive/negative reservoirs, supply bypass; reservoirs' effective C ≥flying cap |
| 1 | 100 nF | PAM supply bypass |
| 1 | 1 kΩ | Headphone EN series |
| 1 | 100 kΩ | Headphone EN pull-down |

## USB and MIDI support

Wiring: [I/O](io.md).

| Qty | Part / value | Rating / role |
| ---: | --- | --- |
| 1 | USBLC6-2SC6 | SOT-23-6; USB data ESD |
| 1 | 1 nF, ≥1 kV | USB shield coupling; 1206 X7R; C9196 (2 kV) |
| 1 | 1 MΩ | USB shield bleed |
| 1 footprint, DNP | 0 Ω | Optional shield bond |
| 1 | 1N4148W | SOD-123; C81598; MIDI IN reverse protection; additional to 44 matrix diodes |
| 1 | 220 Ω | ≥0.25 W, 1206; MIDI IN loop |
| 1 | 100 nF | MIDI optocoupler bypass |
| 1 | 1 kΩ | MIDI receiver pull-up to 3V3_SEED |
| 1 | 33 Ω | ≥0.5 W, 2010; MIDI OUT source; check thermal derating |
| 1 | 10 Ω | ≥0.25 W, 1206; MIDI OUT sink |
| 1 | 220 Ω | MIDI MOSFET gate series |
| 1 | 100 kΩ | MIDI gate pull-down |

## Connectors and mechanical items

| Qty | Item | Requirement |
| ---: | --- | --- |
| 1 | PCB USB-C receptacle | USB 2.0 data + CC1/CC2; ≥3 A total power rating; mechanical mounting tabs |
| 1 | Internal micro-USB male pigtail | Short, shielded, strain-relieved; power conductors rated for Seed branch ≥500 mA; D+/D− preserved as USB pair |
| 1 set | Pigtail PCB termination | Solder pads + strain relief; no additional breakout module |
| 2 | 1×20 female socket strip | 2.54 mm pitch; Seed landing pattern/row spacing, correct insertion height |
| 5 | 3.5 mm TRS jack, XKB **PJ-3200** (C2689690), right-angle through-hole | CN1 mono line input, CN2 stereo line output, CN3 headphones, CN4 MIDI IN, CN5 MIDI OUT. Pads: **4=tip, 2=ring, 3=sleeve**; no switch contact/pad 5. CN4.3 stays on MIDI_IN_SLEEVE_ISO, separate from board ground. Factory assembly retained. Selected 20 November 2026; owner schematic/PCB replacement and affected checks/exports pending. See [audio pin map](audio.md#jacks) and [assembly](jlc-assembly.md) |
| 1 set | PCB probe points (test pads) | 19 pads at 1 mm (18 `Test-Point-0.5mm` fixtures + `5V_M` through-hole `TESTPOINT-TH_BD1.8-D0.5_PD-1`): VBUS_PORT, EFUSE_EN, 5V_MAIN, 3V3_PANEL, 3V3_SEED, GND x8, SWDIO, SWCLK_BOOT0, NRST, PANEL UART TX/RX, LED_END chain; plus 6 standalone GND copper pads; not fitted parts |
| 1 | OLED four-pin connector | Actual module pin order/pitch; 3.3 V, GND, SCL, SDA |
| 1 set | G0 SWD test pads | SWDIO, SWCLK, NRST, GND, 3V3_PANEL reference; no probe power feed. Realised as SWDIO/SWCLK/NRST/GND/3V3_PANEL probe points |
| 1 set | Seed recovery access | Retain access to onboard BOOT/RESET/debug contacts and micro-USB; no extra recovery MCU |
| 32 + 3 | Button caps | Existing round + rectangular panel positions; match switch stems |
| 9 + 1 | Encoder knobs + pot knob | Match shafts and fixed panel |
| 26 | Light guides | Existing panel positions; mechanical/optical fit |
| As needed | Mounting hardware | Seed/OLED/carrier support and cable strain relief |

G0 and Seed UART are direct PCB traces on the same carrier; no separate inter-MCU harness is required. A separate jack board is not needed for this baseline; if layout requires one later, specify its interconnect explicitly.

## Completion boundary

All documented populated electrical parts are listed above. DNP means footprint only, not a fitted part. Selected IC identifiers are recorded; live assembly stock and exact generic footprints are checked against the captured BOM/actual parts before ordering. CAD reference designators, ERC and physical validation follow schematic capture.


Assembly update, 14 November 2026: **C62 is owner-installed after PCBA** (220 pF C0G/NP0, 0603), excluded from factory assembly BOM/placement, retained in the complete hardware list and CAD footprint. Historical audit totals above are unchanged. The 98 other references in the owner’s replacement list were checked live and already match the requested supplier codes/MPNs, including R62–R65; no replacement was necessary.
