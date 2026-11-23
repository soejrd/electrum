# USB and MIDI

30 October 2026 · [Hardware review](../../hardware.md) · [Source evidence](daisy-seed-source-check.md)

## USB-C

Keep one external USB-C port, operating as power sink and USB device. Accepted scope is **stereo USB audio/MIDI**. Seed Full Speed USB is the hardware baseline; no extra USB audio processor, hub or High Speed PHY is selected. USB firmware and host compatibility are unvalidated.

**Selected route: PCB-mounted USB-C receptacle → short internal micro-USB pigtail → Seed onboard USB.** This preserves the normal Seed USB controller and ROM DFU recovery. Seed remains mounted on headers. No enclosure-mounted USB extension or alternate header-USB bootloader is required.

| Connection | Wiring |
| --- | --- |
| USB-C D+ | Join A6/B6 locally; route through USB data ESD protection to micro-USB pin 3 D+ |
| USB-C D− | Join A7/B7 locally; route through USB data ESD protection to micro-USB pin 2 D− |
| Micro-USB pin 1 VBUS | **5V_MAIN after the eFuse**, never raw connector VBUS |
| Micro-USB pin 5 GND | Common ground |
| Micro-USB pin 4 ID | NC, device only |
| Seed physical pin 39 VIN | **NC in this selected route**; module receives protected power through micro-USB |
| Seed physical pins 36/37 | NC; separate USB controller, never parallel with the onboard USB pair |
| USB-C VBUS / GND / CC | Power circuit in [power.md](power.md); CC1/CC2 to TUSB320LAI |
| USB-C SBU1/SBU2 | NC |

Use a USB 2.0 receptacle rated for ≥3 A, with all required VBUS/GND contacts connected. Keep D+/D− together over continuous ground; target 90 Ω differential on PCB and use a short shielded USB pigtail with strain relief. Terminate it to PCB pads or a secured connector; do not add a breakout module. Check the pigtail plug's contact numbering, continuity and color coding before assembly.

Owner decision, 6 November 2026: retain the personal build's two-layer, nominal 1.6 mm, 1 oz board. For phase 5.2, use a compact USB Full Speed pair with 0.254 mm nominal traces, short process-compatible pad escapes and a continuous ground reference; record impedance as **unverified**. The nominal FR-4 Dk ≈ 4.5 is a calculation assumption, not a fabrication guarantee. This accepts departure from the 90 Ω layout target; it does not establish USB signal integrity or replace host/cable testing.

Measured on the 5.2 revision ([snapshot](tasks/pcb/evidence/05_2_handcheck2_snapshot.json)), not assumed: both nets are 0.254 mm wide throughout; the closest DP–DN centre spacing is 0.500 mm, i.e. a **0.246 mm edge gap**, not the 0.152 mm first recorded; the pair runs mainly on the bottom layer (≈64 mm DP / ≈61 mm DN) with ≈9 mm / ≈7 mm on top and **8 transition vias**; net lengths differ by ≈4.3 mm (≈29 ps, negligible at 12 Mbit/s), which shows the pair is not closely coupled end to end.

No controlled-impedance stackup is specified, so this geometry is **estimated at roughly 130–150 Ω differential** on 1.6 mm FR-4 — well above the 90 Ω target and accepted for Full Speed, whose slow edges tolerate the mismatch. At Full Speed the practical risk is the **return path**, not the impedance number: the pair's corridor holds seven foreign bottom-layer tracks, including a 34 mm 5V_MAIN run, so stretches of the pair have no uninterrupted ground directly beneath them. That is the remaining USB item — keep the pair short with a continuous reference, and settle common-mode/EMI behaviour by host and cable testing rather than by calculation. Do not add a four-layer stackup or an impedance coupon for this build.

**Open, does not block 5.2:** the reference-continuity review above is measured but not resolved; no impedance coupon, TDR or eye-diagram measurement exists, and no host/cable test has been run.

USBLC6-2SC6 sits next to USB-C, pinout per manufacturer: pins 1/6 one data line, 3/4 the other, pin 2 GND and pin 5 connector VBUS. Verify symbol/footprint orientation. Connect shield tabs to a shield net with 1 nF / 1 kV and 1 MΩ to ground, plus an unpopulated 0 Ω bonding option; final chassis bonding follows enclosure construction.

Do not connect raw USB-C VBUS directly to the pigtail: that would bypass the eFuse and its protection. Any separate service cable must be disconnected during normal operation; it can independently power Seed. Firmware still needs stereo audio/MIDI descriptors, routing and host validation; the physical interface is specified here.

## Pigtail layout exception

Owner decision, 5 November 2026: the pigtail termination currently uses footprint `CONN-TH-5P-P2.50_HX-2.54mm-5p-wz-ms`, but only its five pins are intended, without the depicted connector housing. Its housing silkscreen/documentation outline may overlap other placement envelopes. Verify actual hole spacing, pin numbering and wire termination against the fitted pins; the footprint name is not a dimension check. Preserve clearance for copper pads, drills, solder joints, exposed conductors, cable bend and strain relief. Remove or trim misleading fabrication silkscreen over exposed pads; record any housing-only courtyard exception specifically. This exception does not waive electrical or physical clearance. Preserve the USB/power mapping above and reconcile the BOM/assembly description with the actual termination before release.

## TRS MIDI circuit

3.5 mm **Type A**: tip=current return (DIN 5), ring=current source (DIN 4), sleeve=shield (DIN 2).

Both MIDI sockets use **XKB PJ-3200 / C2689690**, selected for all five jacks on 20 November 2026. **Pad 4 = tip, pad 2 = ring, pad 3 = sleeve**; there is no switch contact or pad 5. The manufacturer's diagram/top-view footprint and replacement checks are in [audio](audio.md#jacks). Owner schematic/PCB replacement is pending. Transfer the old sleeve nets from pad 5 to new pad 3 and remove old pad-3 NC flags; retain the Type A signal roles below.

| Ref | tip (4) | ring (2) | sleeve (3) |
| --- | --- | --- | --- |
| CN4 MIDI IN | `MIDI_IN_CATHODE` | `MIDI_IN_RING` | `MIDI_IN_SLEEVE_ISO` |
| CN5 MIDI OUT | `MIDI_OUT_TIP` | `MIDI_OUT_RING` | GND |

| Circuit | Parts and wiring |
| --- | --- |
| IN loop | Ring → 220 Ω, 1%, 0.25 W → H11L1 pin 1 anode; pin 2 cathode → tip. **1N4148W / C81598** antiparallel across LED: cathode to opto pin 1, anode to pin 2. |
| IN optocoupler | **Everlight H11L1S(TA) / C78589**, SMD-6. Pin 6=5V_MAIN, pin 5=GND, 100 nF between them; pin 4=Seed UART4 RX PA1, physical pin 31, with 1 kΩ pull-up to Seed digital 3.3 V pin 38. Pin 3 NC. |
| IN isolation | Sleeve and metallic shell have no DC connection to board ground. Keep cable-side loop traces isolated from local copper. |
| OUT source | 3V3_PANEL → 33 Ω, 1%, ≥0.5 W → ring. |
| OUT sink | **AO3400A / C20917**, SOT-23: pin 2 source=GND; pin 3 drain → 10 Ω, 1%, ≥0.25 W → tip. Pin 1 gate from Seed UART4 TX PA0, physical pin 32, through 220 Ω; 100 kΩ gate-to-source pull-down. Sleeve=GND. |

UART: **31,250 baud, 8-N-1, TXINV=1, RXINV=0, DATAINV=0**. The MOSFET inverts TX; idle gate must be low so the loop is off. Configure inversion before enabling the UART. Keep these pins off the panel UART. Musical MIDI timing stays on Seed.

The 3.3 V output uses the standard 33 Ω/10 Ω arrangement; resistor ratings allow contact shorts. Check loop operation across minimum current and rail/temperature corners during bring-up. H11L1 threshold/delay specifications do not establish a tested receiver across every supply corner.

Sources: [Everlight H11LX](https://en.everlight.com/wp-content/plugins/ItemRelationship/product_files/pdf/H11LX.pdf), [AO3400A](https://www.aosmd.com/res/data_sheets/AO3400A.pdf), [MIDI low-voltage electrical specification](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf), [Type A TRS mapping](https://midi.org/specification-for-trs-adapters-adopted-and-released).

## Programming

Provide access to Seed BOOT/RESET and micro-USB/SWD recovery. Provide panel SWD; the net-level gap list is recorded in [controller recovery access](controller.md#recovery-access-additions--documented-9-november-2026). A panel update protocol/bootloader is later firmware work, not an extra external connector requirement.
