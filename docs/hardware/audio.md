# Audio circuit

30 October 2026 · [Hardware overview](../../hardware.md)

**Selected:** Seed Rev5 WM8731 codec + PAM8908JER / C33233 headphone amplifier. Mono line input, two mono line outputs and stereo headphones; one shared master control. No extra codec, line amplifier or negative supply.

## Seed connections

Physical Seed header numbers, not MCU package pads.

| Connection | Wiring / support parts |
| --- | --- |
| Mono input TS tip | 10 kΩ series → node → Seed pin 16 IN L; node has 10 kΩ to AGND and 220 pF C0G to AGND |
| Input TS sleeve | AGND |
| Unused IN R, pin 17 | AGND; the onboard capacitor isolates codec DC bias |
| LEFT output TS tip | Seed pin 18 OUT L; also feeds headphone input circuit below |
| RIGHT output TS tip | Seed pin 19 OUT R; also feeds headphone input circuit below |
| Output sleeves | AGND |
| Seed AGND pin 20 / DGND pin 40 | Common ground plane, short audio returns; keep LED/headphone power return paths away from input |

Use 1% resistors. Input baseline is **up to 2 Vrms unbalanced line audio**, not microphone, passive guitar or unrestricted studio +24 dBu. The divider gives at most 1 Vrms before codec loading; actual attenuation is greater. Disable unused input in processing.

Rev5 already includes **2.2 µF input coupling**, and **2.2 µF output coupling + 47 kΩ bleed + 100 Ω series per output**. Do not duplicate these parts on the carrier. Line outputs expect ≥10 kΩ loads. At unity gain the PAM8908 input is 19.8 kΩ; in parallel with a 10 kΩ interface, external load is ≈6.64 kΩ. Including the onboard bleed/series network, the coupling corner is approximately 12 Hz. This is the selected simultaneous line/headphone connection; no extra buffer is selected.

Provide one **PESD5V0S1BA bidirectional ESD diode** from each external audio signal to ground, close to its jack (five signals: input, L/R line, L/R headphones). These provide ESD protection, not protection for arbitrary sustained external voltages. The selected PJ-3200 jacks have no switching contacts.

## Jacks

Owner selection, **20 November 2026:** all five sockets CN1–CN5 use **XKB PJ-3200**, right-angle through-hole TRS, **LCSC/JLCPCB C2689690**, factory-soldered by JLCPCB. This replaces PJ-320A / C2884926. The owner will replace the symbols/footprints and routing in the schematic and PCB; this is a documented connection specification, not an applied or verified CAD change.

The [manufacturer A0 drawing](../../reference/XKB_PJ-3200_datasheet_C2689690.pdf) shows three electrical terminals, numbered **2, 3, 4**, and an explicitly labelled **PCB layout top view**. Read its contact diagram as follows; symbol pin numbers must match the numbered footprint pads:

| Symbol pin / footprint pad | Plug contact | Audio use |
| --- | --- | --- |
| 4 | Tip | Left / mono signal |
| 2 | Ring | Right signal; grounded on mono input |
| 3 | Sleeve | Ground / headphone return |

There is **no switch contact and no pad 5** in this selection. Do not carry over the PJ-320A's pad-3 No-Connect flag: sleeve connections move from old pad 5 to **new pad 3**. Reconnect by function when replacing the library devices, rather than assuming automatic pin-number matching is sufficient.

| Ref | Replaces | tip (4) | ring (2) | sleeve (3) |
| --- | --- | --- | --- | --- |
| CN1 | J4 | `AUDIO_IN_TIP` | GND | GND |
| CN2 | J5 + J6 | `AUDIO_OUT_L` | `AUDIO_OUT_R` | GND |
| CN3 | J7 | `HEADPHONE_L` | `HEADPHONE_R` | GND |

The line input is mono, so its ring goes to ground: a TS plug shorts the ring contact to sleeve, and grounding the ring also keeps it from floating with no plug inserted. CN2 carries stereo line output, tip left and ring right. Headphone sleeve CN3.3 carries the amplifier ground return, with the quiet SGND sense connection described in [placement](pcb-placement.md). MIDI socket nets and sleeve isolation are owned by [I/O](io.md#trs-midi-circuit).

Use the **PJ-3200-specific footprint**, not the retired PJ-320A footprint. The drawing specifies a nominal **14 × 6 × 5 mm** body, **4.8 mm** transverse terminal spacing, three **1.2 × 0.6 mm** PCB terminal openings and two **1.2 mm** locating holes. Terminal longitudinal positions and the plug-axis/board-edge relationship must follow the drawing; similar body dimensions do not establish footprint compatibility. Preserve the fixed socket openings by checking the plug-axis position and height, body clearance and locating pegs during replacement.

Before ordering, complete the owner's replacement, verify all three pad nets on each socket against these tables and the MIDI table, remove obsolete pad-3 NC flags, recheck MIDI IN isolation, rerun affected connectivity/DRC/pours and regenerate BOM/placement/fabrication files. The 19 November owner confirmations remain the baseline for unchanged work; they do not certify this later replacement. The retired PJ-320A supplier-mapping enquiry no longer gates the selected part. Continuity-check tip→4, ring→2 and sleeve→3 on the first fitted PJ-3200 as part of bring-up; no physical measurement is claimed here.

## PAM8908JER pin connections

U-QFN3030-16, manufacturer land pattern; do not substitute a generic QFN footprint.

| Pin | Connection |
| --- | --- |
| 1 INL− | 1 µF non-polar capacitor to audio ground |
| 2 INL+ | Seed OUT L through 1 µF non-polar capacitor |
| 3 INR+ | Seed OUT R through 1 µF non-polar capacitor |
| 4 INR− | 1 µF non-polar capacitor to audio ground |
| 5 OUTR | Headphone TRS ring |
| 6 G0 / 7 G1 | G0 to 5V_MAIN; G1 to ground: **0 dB gain** |
| 8 HPVSS | 2.2 µF ceramic to PGND; internal pump output, no external supply |
| 9 CAP− / 11 CAP+ | 2.2 µF flying capacitor between these pins |
| 10 PGND | Ground plane; local supply/charge-pump capacitor returns |
| 12 HPVDD | 2.2 µF ceramic to PGND; internal pump output, no external supply |
| 13 EN | Seed pin 8 D7 through 1 kΩ; 100 kΩ to ground, default OFF |
| 14 PVDD | 5V_MAIN; 2.2 µF + 100 nF local bypass to PGND |
| 15 SGND | Kelvin trace to headphone sleeve ground, per datasheet |
| 16 OUTL | Headphone TRS tip |
| Exposed pad | Solder to manufacturer landing pad, connected to PGND |

Headphone sleeve goes to ground. No large output capacitors or series output resistors. Use ≥10 V X5R/X7R pump/supply capacitors, allowing for DC bias; output reservoirs must have effective capacitance ≥flying capacitor. Place capacitors immediately beside their pins and keep the pump loop short. Input capacitors are 1 µF ≥10 V X5R/X7R per the PAM datasheet; four required, including the AC-grounded inputs.

Selected for DT 770 Pro 80 Ω and CHU II; output capability accepted by the owner.

## Master control and startup

**9 mm single-gang B10K linear pot** endpoints → 3V3_PANEL/GND; wiper → 1 kΩ → G0 PA0, with 100 nF from PA0 to ground. Seed applies smoothed gain to physical outputs after the USB recording tap; minimum mutes. USB recording level stays independent.

Start silent with PAM8908 EN low. Enable after main supply, codec and pot state settle, then ramp audio. For [software standby](power.md#software-standby-and-wake), ramp audio down and set PAM8908 EN low before G0 disables main power; no relay or extra hardware is required. USB removal still cuts power without a shutdown delay. Check insertion and power-removal transients during normal board bring-up.

## Evidence and status

Checked against the manufacturer-authored [Rev5 datasheet, schematic 4/4, PDF page 18](../../reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf), the [XKB PJ-3200 drawing](../../reference/XKB_PJ-3200_datasheet_C2689690.pdf) and [PAM8908 datasheet, single-ended application and pin table](https://www.diodes.com/datasheet/download/PAM8908.pdf).

**Electrical connection baseline specified.** PJ-3200 pin mapping and footprint requirements are documented above; owner CAD replacement and affected release checks remain pending. The 12 November PJ-320A A0/A1 discrepancy is historical evidence in [task 6](tasks/pcb/06-check-release.md#pj-320a-factory-installation-requested-revisioncontact-gate-still-open), superseded by the 20 November part selection. Production audio rate, firmware and assembled-board qualification remain separate work.

C62 assembly decision, 14 November 2026: omit from JLCPCB assembly; owner hand-fits **220 pF C0G/NP0, 0603** after PCBA. Retain its footprint and connections. The proposed X7R C1603 substitution was not applied. Schematic BOM inclusion is disabled and the assembly note identifies owner population; C62 is required in the finished instrument, not electrically optional.
