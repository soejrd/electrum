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

Provide one **PESD5V0S1BA bidirectional ESD diode** from each external audio signal to ground, close to its jack (five signals: input, L/R line, L/R headphones). These provide ESD protection, not protection for arbitrary sustained external voltages. Unused switching contacts remain NC.

## Jacks

All audio jacks are the same part so one mechanical outline covers every panel opening: **XKB PJ-320A**, right-angle through-hole, [LCSC C2884926](https://www.lcsc.com/product-detail/C2884926.html), owner-soldered. The symbol and footprint are numbered **2, 3, 4, 5**; the manufacturer drawing numbers the same contacts **1, 2, 3, 4**. Assigning by contact, not by number:

| Pad | Manufacturer pin | Contact | Audio use |
| --- | --- | --- | --- |
| 4 | 4 | tip (deepest) | left / mono signal |
| 2 | 3 | ring | right signal |
| 5 | 1 | sleeve / barrel | ground |
| 3 | 2 | switch (distinct leaf) | No-Connect on every jack |

| Ref | Replaces | tip (4) | ring (2) | sleeve (5) |
| --- | --- | --- | --- | --- |
| CN1 | J4 | `AUDIO_IN_TIP` | GND | GND |
| CN2 | J5 + J6 | `AUDIO_OUT_L` | `AUDIO_OUT_R` | GND |
| CN3 | J7 | `HEADPHONE_L` | `HEADPHONE_R` | GND |

The line input is mono, so its ring goes to ground: a TS plug shorts the ring contact to sleeve, and grounding the ring also keeps it from floating with no plug inserted. CN2 uses a stereo socket for the two mono line outputs, tip left and ring right. Headphone sleeve carries the amplifier SGND return; the outputs remain stereo TRS. The switch contacts are unused and carry No-Connect flags.

**Pad assignment must be confirmed on the physical parts before the PCB is ordered.** The contacts follow the manufacturer drawing, which does not label tip/ring/sleeve textually, and pin 2 is ring while pin 3 is the switch. Continuity-check a 3.5 mm plug — tip to pad 4, ring to pad 2, sleeve to pad 5 — on the first jack of the build; a transposed 2/3 would put one channel on the dead switch contact.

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

Start silent with PAM8908 EN low. Enable after main supply, codec and pot state settle, then ramp audio. Direct power cutoff remains selected; no relay or delayed shutdown. Check insertion and power-removal transients during normal board bring-up.

## Evidence and status

Checked against the manufacturer-authored [Rev5 datasheet, schematic 4/4, PDF page 18](../../reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf), the [XKB PJ-320A drawing](../../reference/XKB_PJ-320A_datasheet_C2884926.pdf) and [PAM8908 datasheet, single-ended application and pin table](https://www.diodes.com/datasheet/download/PAM8908.pdf).

**Electrical connection baseline specified.** Jack footprint, pad map and ESD parts are selected (see [Jacks](#jacks)); remaining work is the physical continuity check on the real parts and assembled-board checks. Production audio rate and USB routing are software/interface work, not additional analogue hardware.
