# Schematic BOM

30 October 2026 · [Wiring index](../../hardware.md)

Quantities are **per instrument**, grouped by circuit. Add all groups; shared values on different rows are separate components. Seed's onboard components are excluded. This is the schematic-entry list, not a CAD-exported assembly BOM; reference designators follow schematic capture.

Unless stated otherwise: resistors **0603 imperial, 1%, ≥0.1 W**; ceramic capacitors **0603 imperial, X7R, ≥10 V**. Larger capacitor packages are acceptable where needed to meet effective capacitance. Generic mechanical parts need the purchased part's footprint/contact numbering; no sourcing search requested.

## Main parts and modules

| Qty | Part | Package / identifier |
| ---: | --- | --- |
| 1 | Daisy Seed Rev5 | Owner's module; removable headers |
| 1 | STM32G0B1RCT6 | LQFP64; C3034735 |
| 1 | TUSB320LAIRWBR | RWB X2QFN-12; C132554 |
| 1 | TPS259470ARPWR | RPW QFN-10; C3662799 |
| 1 | TLV70433DBVR | SOT-23-5; C94917 |
| 1 | PAM8908JER | U-QFN3030-16 + exposed pad; C33233 |
| 1 | SN74AHCT1G125DBVR | SOT-23-5; C7484 |
| 1 | H11L1S(TA), Everlight | SMD-6; C78589 |
| 1 | AO3400A | SOT-23; C20917 |
| 28 | WS2812B-2020-V6 | Exact Worldsemi 2×2 mm footprint; C52917434 |
| 1 | SSD1309 OLED module | 2.42 inch, 128×64, four-pin I²C, 3.3 V supply |

## Power support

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
| 43 | 1N4148W | SOD-123; C81598; matrix diodes |
| 9 | 10 kΩ | Matrix column pull-ups |
| 19 | 10 kΩ | 18 encoder A/B pull-ups + encoder-9 push pull-up |
| 35 | Momentary tactile switch | Generic mechanical part; existing cap/panel geometry |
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
| 1 | 1 nF, ≥1 kV | USB shield coupling; 1206 X7R; C48579680 |
| 1 | 1 MΩ | USB shield bleed |
| 1 footprint, DNP | 0 Ω | Optional shield bond |
| 1 | 1N4148W | SOD-123; C81598; MIDI IN reverse protection; additional to 43 matrix diodes |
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
| 3 | 6.35 mm TS socket | Mono input + L/R line outputs; insulated body preferred |
| 1 | 6.35 mm TRS socket | Stereo headphones; insulated body preferred |
| 2 | 3.5 mm TRS socket | Type A MIDI wiring; MIDI IN body/sleeve isolated from board ground |
| 1 | Rear SPST power switch | Owner-supplied external switch; ≥3 A DC at ≥5 V; two active pads cut VBUS, not ground; optional third pad |
| 1 set | Rear switch harness termination | Three 3 A-rated PCB pads or connector (J3); common to PWR_IN, one throw to VBUS_PORT |
| 1 | OLED four-pin connector | Actual module pin order/pitch; 3.3 V, GND, SCL, SDA |
| 1 set | G0 SWD test pads | SWDIO, SWCLK, NRST, GND, 3V3_PANEL reference; no probe power feed |
| 1 set | Seed recovery access | Retain access to onboard BOOT/RESET/debug contacts and micro-USB; no extra recovery MCU |
| 32 + 3 | Button caps | Existing round + rectangular panel positions; match switch stems |
| 9 + 1 | Encoder knobs + pot knob | Match shafts and fixed panel |
| 28 | Light guides | Existing panel positions; mechanical/optical fit |
| As needed | Mounting hardware | Seed/OLED/carrier support and cable strain relief |

G0 and Seed UART are direct PCB traces on the same carrier; no separate inter-MCU harness is required. A separate jack board is not needed for this baseline; if layout requires one later, specify its interconnect explicitly.

## Completion boundary

All documented populated electrical parts are listed above. DNP means footprint only, not a fitted part. Selected IC identifiers are recorded; live assembly stock and exact generic footprints are checked against the captured BOM/actual parts before ordering. CAD reference designators, ERC and physical validation follow schematic capture.
