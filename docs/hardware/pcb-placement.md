# PCB placement guide

For placement on the existing board, manually or through the [gated PCB restart](tasks/pcb/05-build-pcb.md). Preserve fixed panel parts; the restart permits moving the Seed/socket assembly and requires all components on top. Use this guide for local component ownership and routing requirements. No PCB was inspected or changed to produce it. 20 November 2026: CN1–CN5 are selected as XKB PJ-3200 / C2689690; owner footprint/routing replacement is pending. Preserve the fixed plug-opening positions; use the replacement drawing in [audio](audio.md#jacks).

Designators/nets are checked against the [task-4 netlist](tasks/schematic/evidence/04_MD-01_netlist_protel2.txt), [BOM](bom.md) and circuit documents. If later substitutions/reannotation changed them, follow the **function and actual connected pins**, not the old reference number alone. Parts sharing a supply net are not physically interchangeable: each bypass capacitor belongs at its assigned IC.

## Placement order and priorities

1. Keep panel controls, LEDs, OLED, Seed sockets and external interfaces at their mechanically required positions. Reserve Seed plug/BOOT/RESET access, insertion height and owner-soldering clearance.
2. Place ICs near their functional interfaces; then their critical local capacitors **before** ordinary resistors.
3. Place protection at cable entry, then filters/dividers/pull-ups. Check routing feasibility before fixing remaining positions.

**Adjacent** below means same side as the IC where practical, with a very short pin-to-capacitor trace and ground return. Think a few millimetres, not the other side of the block; this is a layout target, not a universal manufacturer distance limit. Put a ground via beside the grounded pad where a plane is used. A physically close capacitor with a long detour is not a short bypass loop.

Use a continuous common ground reference. Keep LED/pump/headphone supply-current paths out of input/reference returns; do not create separate ground islands or run USB/signals over plane breaks. Final power-trace widths depend on copper, stack-up and allowed temperature rise.

## Main parts and interfaces

| Parts | Where / what to preserve |
| --- | --- |
| U5 Seed | Owner position is the starting candidate; task 5 permits shifting the module/socket assembly while preserving the actual socket pattern. Leave underside, USB plug/cable bend, BOOT/RESET and service access clear. VIN 39 and header USB 36/37 remain NC. |
| U3 panel MCU | Near the control-signal fan-in; leave space at pads 6–9 for reference/supply capacitors. Route ADC/reference away from LED data and power-current loops. |
| U1 LED buffer | Near LED1 / beginning of the data chain; reserve C33 at pins 5/3 and R1 at output pin 4. |
| U2 eFuse | In the PWR_IN → 5V_MAIN distribution path, near the direct VBUS_PORT/PWR_IN input path. Keep IN/OUT copper short and capable of the full documented load. |
| U4 panel LDO | Near U3/U6 supply region and PWR_IN feed; reserve input/output capacitors at its pins and useful thermal copper. |
| U6 CC controller | Near USB-C J1; short CC routes after their ESD devices. Keep its low-current control wiring away from eFuse/LED load paths. |
| U7 headphone amp | Near headphone cable terminal CN3; input capacitors on input side, charge-pump cluster at pump pins, output routes toward CN3. Keep pump nodes away from Seed line input. |
| U8 MIDI optocoupler | Between CN4 cable-side loop and board-side logic. Preserve isolation between input/sleeve side and board ground; no accidental copper bridge. |
| Q1 MIDI driver | Near CN5/R50. Short gate network and direct source-ground return. |
| J1 USB-C | Board/enclosure edge; confirm physical fit before routing. D46–D49 form the nearby protection area. |
| J2 micro-USB pigtail | Accessible cable termination with strain relief and USB-pair path to J1. Protected 5V_MAIN power, not raw VBUS. |
| CN1 / CN2 / CN3 | PJ-3200 C2689690 mono IN / stereo line OUT / headphones. Pads **4=tip, 2=ring, 3=sleeve**; no switch contact/pad 5. Replace the footprint using the manufacturer top view and verify plug-axis height/position at the fixed openings. Keep headphone return out of line-input return. |
| CN4 / CN5 | PJ-3200 C2689690 MIDI IN / OUT: pads **4=tip, 2=ring, 3=sleeve**. CN4.3 stays isolated on MIDI_IN_SLEEVE_ISO; CN5.3 is GND. Remove the old pad-3 NC flags and transfer sleeve nets by function. Verify the new footprint/pad map per audio.md/io.md before ordering. |
| SW1–SW27, SW32–SW36, SW37, SW42–SW44 | Fixed 36 panel positions; retain cap/shaft clearance and owner soldering access. SW37 completes the six-button yes/no/up/down/left/right array; place it at the missing panel slot between SW34/SW36, near (109.9, 44.9) mm on the current floorplan. |
| ENC01–ENC09, R25, OLED1 | Fixed panel/module positions. Hand-installed; retain footprints and clearance despite exclusion from JLC assembly files. |
| LED1–LED26 | Fixed optical positions and correct pin-1/chain orientation. Each gets its own local capacitor. |

## Capacitors — exact local owners

| Parts | Place next to | Routing / caution |
| --- | --- | --- |
| C1–C26, 100 nF | Corresponding LED1–LED26 VDD pin 4 / GND pin 2 | One local bypass per LED; do not collect them into a capacitor bank. |
| C27, 100 nF | U3 VDD/VDDA pad 8, ground pad 9 | First priority at the supply pin; short supply/ground loop. |
| C28, 4.7 µF | U3 supply cluster, behind C27 | Local reservoir; not a substitute for C27 at the pin. |
| C29, 100 nF + C30, 1 µF | U3 VREF+ pad 7, ground pad 9 | Keep reference path quiet; C29 closest to pin. Avoid shared LED return impedance. |
| C31, 100 nF | U3 VBAT pad 6 | Local bypass even though VBAT shares 3V3_PANEL. |
| C32, 100 nF | U3 NRST pad 12 | With R19; keep reset node short, away from fast lines. |
| **C33, 100 nF** | **U1 VCC pin 5 / GND pin 3** | **LED-buffer bypass: directly beside U1, not beside an arbitrary LED or power connector.** |
| C50, 100 nF | U3 PA0 ADC pad 17 | R21 and C50 form the pot filter; capacitor belongs at ADC end, not the distant pot. |
| C53, 1 nF / ≥1 kV | USB shield entry at J1, with R26/R27 | Deliberate shield-to-ground network; retain voltage rating and footprint clearance. Do not bypass it with shield copper accidentally tied to GND. |
| C54, 100 nF | U2 IN pin 5 / GND pin 8 | Assigned local eFuse input bypass; same PWR_IN net as C57, but a separate local owner. |
| C55, 1 µF | U2 OUT pin 6 | Local output bypass; short ground return. LED bulk stays at its branch entry. |
| C56, 10 nF | U2 dVdt pin 7 / GND pin 8 | Tiny, quiet timing node; keep clear of IN/OUT load copper and noisy routes. |
| C57, 100 nF | U4 IN pin 2 / GND pin 1 | LDO local input bypass. |
| C58, 2.2 µF | U4 OUT pin 3 / GND pin 1 | Stability capacitor: short loop and required effective capacitance after bias. |
| C59, 100 nF | U6 VDD pin 12 / GND pin 10 | CC-controller local bypass. |
| C60, 10 nF | U3 PA1 pad 18, with R38/R39 | VBUS ADC filter; keep divider midpoint compact/clean. |
| C61, 10 nF | U3 PA4 pad 21, with R40/R41 | Seed-rail ADC filter; same quiet-node rule. |
| C62, 220 pF C0G | Input-divider junction R43/R44 near U5 audio IN L pin 16 | After connector-side protection; short RF-shunt return to quiet ground. |
| C63, 1 µF | U7 INL− pin 1 | AC-grounded input; short quiet return. |
| C64, 1 µF | U7 INL+ pin 2 | Series from Seed line L; keep post-cap input trace short. |
| C65, 1 µF | U7 INR+ pin 3 | Series from Seed line R; same rule. |
| C66, 1 µF | U7 INR− pin 4 | AC-grounded input; keep pump current out of return. |
| C67, 2.2 µF | U7 HPVSS pin 8 to PGND | Negative pump reservoir; internal rail, not an external supply input. |
| C68, 2.2 µF | Between U7 CAP− pin 9 and CAP+ pin 11 | **Flying capacitor: neither terminal goes to ground.** Short, compact loop; no long parallel run beside audio inputs. |
| C69, 2.2 µF | U7 HPVDD pin 12 to PGND | Positive pump reservoir; cluster with C67/C68. |
| C70, 2.2 µF + C71, 100 nF | U7 PVDD pin 14 / PGND pin 10 | Local amplifier bypass; C71 closest to pin. Manufacturer calls for PVDD bypass within 5 mm. |
| C72, 100 nF | U8 VCC pin 6 / GND pin 5 | Board-side optocoupler bypass; keep off isolated MIDI input loop. |
| C73, 470 µF | 5V_MAIN entry to the distributed LED branch | Broad power/ground path; positive to 5V_MAIN. Space for actual can diameter/height. Does not replace C1–C26. |

For U7: solder exposed pad to its specified ground landing; keep PGND pump loops compact. Run SGND pin 15 as a quiet sense return toward headphone sleeve CN3.3; headphone load current must not flow through a thin SGND sense trace. Both returns remain part of common ground.

## Resistors

| Parts | Where / why |
| --- | --- |
| R1, LED data series | Beside U1 output pin 4, before the route to LED1 DI. Short first-LED link. |
| R2, LED input pull-down | At U1 input pin 2; local default-low state. |
| R3/R4; R5/R6; R7/R8; R9/R10; R11/R12; R13/R14; R15/R16; R17/R18; R22/R23 | A/B pull-ups for ENC01–ENC09 respectively. Group near U3 receiving inputs for tidy routing; proximity is less critical than bypass caps. Preserve A/B identity and encoder common=GND. |
| R19 | With C32 at U3 NRST pad 12. |
| R20, panel-TX pull-up | Near Seed receiving UART pin 15; pulls to 3V3_SEED, not 3V3_PANEL. |
| R21, pot ADC series | Near U3 PA0 pad 17, immediately before C50/ADC node. |
| R24 | Near U3 PC8 pad 48, encoder-9 push pull-up. |
| R25 | Physical master pot, fixed panel position; leave hand-soldering access. |
| R26 / R27 | USB shield network with C53 near J1. R27 is **DNP**, not a routine ground bridge. |
| R28 / R29 | At U2 EN pin 1; R29 provides local default-off pull-down. |
| R30 / R31 | Compact OVLO divider at U2 pin 2. Sense PWR_IN; route midpoint away from load-current loops. |
| R32 | At U2 ILM pin 9 with direct quiet GND reference. Do not return through LED power copper. |
| R33 | Fault pull-up near U3/U2 interface; not placement-critical. |
| R34 | Near U6 VBUS_DET pin 4; keep its high-impedance detector node short. |
| R35 / R36 / R37 | U6 interrupt / SDA / SCL pull-ups; group in CC-controller region. |
| R38 / R39 | VBUS divider near U3 PA1 pad 18 and C60. Bring PWR_IN to upper resistor; keep midpoint short and clean. |
| R40 / R41 | Seed-rail divider near U3 PA4 pad 21 and C61; keep midpoint short. |
| R42 | Series resistor for D50 status LED; near LED is convenient, not electrically critical. |
| R43 / R44 | Audio-input divider with C62 near Seed pin 16; short quiet input node, away from LED/pump nodes. |
| R45 / R46 | Near U7 EN pin 13; R46 local pull-down. |
| R47 | In isolated CN4 ring → U8 LED path; near U8 input/CN4. Retain ≥0.25 W rating and isolation from board ground. |
| R48 | Near U8 output pin 4; pulls to 3V3_SEED. Short MIDI_RX route to Seed pin 31. |
| R49 / R50 | MIDI OUT source/ring and sink/tip current resistors near CN5/Q1. Leave thermal space; retain ≥0.5 W / ≥0.25 W ratings. |
| R51 / R52 | At Q1 gate pin 1; R51 series at gate, R52 gate-source pull-down locally. |
| R53–R61 | Matrix COL1–COL9 pull-ups respectively; group near U3 column inputs. No special orientation beyond correct nets. |

## Diodes and protection

| Parts | Placement / connection requirement |
| --- | --- |
| D1–D27 | Beside corresponding SW1–SW27; matrix anode faces switch, cathode faces row. |
| D28–D31 | Beside ENC05–ENC08 push contacts respectively. |
| D32–D36 | Beside SW32–SW36 respectively. |
| D37–D40 | Beside ENC01–ENC04 push contacts respectively. |
| D41 | Beside SW37; matrix anode faces switch, cathode faces row (`MATRIX_ROW5`). Added 9 November 2026 with SW37. |
| D42 / D43 / D44 | Beside **SW43 / SW42 / SW44**, respectively; numbering is not one-to-one here. |
| D46 | VBUS TVS at J1 entry; short, wide shunt return to ground, not through sensitive return tracks. |
| D47 / D48 | CC1 / CC2 ESD near J1. Connector → protection pad → protected route; minimize shunt stubs. |
| D49 | USB data ESD near J1; preserve differential pair geometry and short ground connection. VBUS reference is VBUS_PORT, not switched 5V_MAIN. |
| D50 | Owner-positioned at the top edge on 5 November 2026: native PCB centre (121.031, 101.600) mm, rotation 0°, Top. Preserve this optical position; R42 is beside it at (119.0, 101.5) mm, rotation 90°. |
| D51 | At CN1 audio-input cable entry, ahead of R43 divider. |
| D52 | Across U8 input LED pins 1/2; reverse protection, **not a matrix diode**. In this selected C81598 device, K=1/A=2; check actual pads. |
| D54 / D55 | At CN2 line-output tip / ring respectively. |
| D56 / D57 | At CN3 headphone tip / ring respectively. |

## Routing — two layers, 1 oz copper

Owner-confirmed stack-up. **0.254 mm is a signal default, not a universal width.** These are engineering starting targets for external copper, not guaranteed ampacity or sign-off. Final sizing must include actual length, current, temperature, copper thickness, vias and voltage drop.

| Connection | Starting width / approach |
| --- | --- |
| Buttons, encoders, UART, I²C, reset, control lines, analogue signals | 0.254 mm normally suitable; short narrower escapes may be needed at fine-pitch pads, within fabrication rules. Keep ADC/audio paths short and quiet. |
| 3V3_PANEL distribution, allocated 100 mA | 0.4–0.5 mm convenient for the trunk; local short branches may use 0.254 mm. |
| VBUS_PORT directly connected to PWR_IN, J1 → U2 | 2 mm where space permits, or broad pours. Design the shared path for the documented 3 A source/protection envelope; SW29 is omitted. |
| 5V_MAIN shared trunk after U2 | 2 mm or broad pour until the loads branch. All connected USB power contacts must participate; avoid hidden bottlenecks. |
| LED 5 V branch, allocated 1.12 A | About 1 mm or wider/pour; use broad distributed feeds rather than carrying the entire branch through a thin chain of pad connections. |
| Seed 5 V branch, allocated 500 mA | About 0.5–0.75 mm; include pigtail conductor/termination resistance. |
| Headphone-amp 5 V branch, allocated 150 mA | About 0.5 mm, with the local bypass/pump layout taking priority. |
| USB_DP / USB_DN | Route together as a differential pair; width **and gap** depend on stack-up. Target 90 Ω differential. Do not assume the 0.254 mm signal default provides this. Keep the short Full Speed link simple; avoid unnecessary tuning meanders, stubs and layer changes. |
| Ground | Continuous GND copper, not long 0.254 mm daisy-chain returns. |

Example, not a thermal rating: 100 mm of 0.254 mm-wide, 35 µm copper has about 0.19 Ω resistance and drops about 0.39 V at 2 A. At 2 mm width it is about 0.025 Ω / 0.05 V. These figures exclude the return path, connectors, temperature rise and eFuse resistance.

### Ground pours

- Start with a bottom-layer GND pour/reference kept as unbroken as practical. Route most signals on top; keep bottom crossings short and check they do not cut the return plane into strips.
- Optional top GND copper uses the **same GND net**, joined to bottom with stitching vias. Avoid isolated islands and long narrow ground connections. Refill pours after routing changes.
- Do not split audio AGND and digital GND into separate islands. Separate noisy and sensitive current paths through component/trace arrangement on common ground. Avoid signals crossing gaps/slots in the reference copper.
- Put ground vias near bypass/ESD return pads. When power changes layers, size the via path for current; do not funnel a wide high-current pour through one tiny via or narrow thermal-relief spokes.
- Preserve the deliberate exceptions: **CN4 MIDI-IN sleeve/input-side isolation** and the **USB_SHIELD coupling network**. A general GND pour must not bridge them accidentally.

### Route/check first

1. Local bypass and U7 flying/reservoir loops; direct quiet ADC/reference paths.
2. Short J1 → D49 → J2 USB pair over continuous reference copper; protection at connector entry.
3. Shared 5 V input path and LED distribution; check narrow necks, pad escapes, thermal spokes, vias and cable terminations.
4. Audio and headphone outputs/returns, away from LED/pump current paths; keep U7 SGND sensing out of the output-current route.
5. Remaining control wiring. Then refill copper, check ground connectivity/islands and run DRC/unrouted checks. Review actual current paths manually: DRC alone does not calculate voltage drop or validate grounding.

Ground/USB references: [TI mixed-signal grounding](https://www.ti.com/lit/an/slyt512/slyt512.pdf), [TI USB layout guidance](https://www.ti.com/video/6087491555001). The width targets above are project guidance, not values copied from those references.

## Before routing the remaining parts

- Confirm every bypass capacitor is physically at its intended pin, not merely on the correct global power net. Route these loops first, followed by USB and U7 pump loops.
- Keep unprotected connector routes short; place ESD before traces travel across the board. Audio/MIDI cable grounds follow their circuit roles, especially isolated CN4 sleeve.
- Owner installs OLED, encoders, pot, switches and Seed; keep footprints and soldering clearance while omitting these from PCBA BOM/placement. Confirm top/bottom pad orientation before placing parts on the back.
- The SWDIO/SWCLK/NRST/GND/3V3_PANEL-reference pads near U3 are realised as probe-pad designators (SWDIO, SWCLK, NRST and the GND/3V3_PANEL probes), enlarged to 1 mm; keep them accessible with modules fitted. Optional OLED pull-ups, if later fitted, go near the I²C bus with one effective pull-up pair.
- After Basic substitutions, retain local placement roles and check actual land patterns, capacitor bias requirements and diode pin numbering again.

Sources: [PAM8908 application/layout](https://www.diodes.com/datasheet/download/PAM8908.pdf), [TPS25947 layout](https://www.ti.com/lit/ds/symlink/tps25947.pdf), [AHCT buffer supply bypass](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf), and circuit references linked from [hardware.md](../../hardware.md). These are placement instructions, not verification of your current board.
