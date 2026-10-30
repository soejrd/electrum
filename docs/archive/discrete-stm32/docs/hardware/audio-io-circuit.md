# Audio and MIDI circuit baseline

> **Superseded architecture — 30 October 2026.** AIC3204 wiring, levels and headphone-drive calculations below are superseded. Use Seed Rev5 audio headers plus a separately selected headphone amplifier and revised protection/conditioning. TRS MIDI circuit concepts remain useful, but engine UART moves to Seed UART4 PA0/PA1; recheck inversion, voltage and power-off behavior. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Audio](audio.md) · [I/O](io.md) · 26 October 2026

Values below are the schematic starting point, calculated from the selected ICs. Footprint/ESD review and bench measurements remain release gates; this is not a tested schematic.

## Codec connections

TLV320AIC3204IRHBR, RHB-32. Supply both IOVDD and LDOIN from the switched main domain; never the standby rail.

| Codec pin | Connection |
| --- | --- |
| 6 IOVDD | Main 3.3 V, local 100 nF + 10 µF |
| 26 LDOIN/HPVDD | Filtered main 3.3 V, local 100 nF + 22 µF; provision a 0 Ω filter link initially |
| 30 LDO_SELECT | 10 kΩ to IOVDD, enabling internal digital LDO |
| 24 AVDD; 29 DVDD | Internal LDO outputs: each 1 µF ceramic to ground, **no external 3.3 V connection** |
| 18 REF | 10 µF to local ground; no external load |
| 7, 17, 28 and exposed pad | Ground plane; short local capacitor returns |
| 12 SPI_SELECT | Ground: I²C mode, 7-bit address 0x18 |
| 9 SCL; 10 SDA | H743 I²C; one pair of 2.2 kΩ pull-ups to main 3.3 V |
| 31 RESET | H743 reset GPIO, 10 kΩ pulldown; hold low until supply and clocks are ready |
| 1 MCLK; 2 BCLK; 3 WCLK | H743 clocks; source-side 22 Ω series footprints |
| 4 DIN; 5 DOUT | H743 playback TX and capture RX respectively; 22 Ω at each transmitting end |
| 13 IN1_L | Mono input circuit below |
| 14–16, 20–21 unused analogue inputs | Disconnect in routing registers; AC-ground through 100 nF per input |
| 19 MICBIAS | Disabled and unconnected |
| 8 SCLK/MFP3 | Unused input held low with 10 kΩ; disable secondary functions |
| 11 MISO/MFP4; 32 GPIO/MFP5 | Unconnected, configured inactive |

Pin numbers and capacitor requirements: [TI datasheet, §§6, 7.9 and 10](https://www.ti.com/lit/ds/symlink/tlv320aic3204.pdf). Check effective ceramic capacitance at bias; capacitors on LDO outputs are stability components.

## Levels and coupling

Use 1% input resistors: **jack tip → 18 kΩ → divider node → 1 µF non-polar coupling → IN1_L**; **3.3 kΩ** from divider node to ground. Add **220 pF C0G** at the divider node for RF filtering. Jack sleeve goes to local ground. Route IN1_L through a 40 kΩ internal input resistor, matching common-mode return selection, with PGA initially 0 dB; disable AGC and analogue bypass.

Calculated unloaded attenuation is 0.155 (−16.2 dB); the codec input reduces this slightly. A 2 Vrms source therefore reaches less than 310 mVrms. This leaves margin below the **375 mVrms** converter level used with 0.75 V common mode. Input impedance is approximately 21 kΩ and coupling cutoff approximately 3 Hz with the selected route. This is a 2 Vrms line-input baseline; +18/+24 dBu equipment needs a different attenuator. Reserve connector-side ESD footprints; their clamp voltage/leakage and fault-current path must be qualified before release. The divider alone does not establish arbitrary overvoltage protection.

| Output | Starting circuit per channel | Calculated low-frequency corner |
| --- | --- | --- |
| LOL pin 22 / LOR pin 23 | 4.7 µF non-polar coupling, 100 Ω series, 100 kΩ jack-side bleed to ground; TS tip signal | About 3.7 Hz with 10 kΩ external load, including bleed |
| HPL pin 25 / HPR pin 27 | 1000 µF, ≥6.3 V low-ESR electrolytic, positive toward codec; 1 Ω series; 100 kΩ jack-side bleed | About 10 Hz at 15 Ω; 2 Hz at 80 Ω, nominal capacitance |

Headphone tip=L, ring=R, sleeve=ground. Keep headphone return currents away from the input/reference return. Use Class-AB drivers, no BTL wiring. The 1000 µF parts deliberately trade board area for bass response: with −20% capacitance, cutoff is about 12.4 Hz at 15 Ω. Check ESR, package fit and insertion transients. Connector-side output ESD protection remains to qualify.

Start driver gains at 0 dB and digital DAC attenuation at −20 dB, then measure loaded level/clipping. Do not promise 2 Vrms line output or a specific headphone loudness from supply voltage alone. Line and headphone drivers must be tested simultaneously; same stereo program on both.

## Clocking and startup contract

H743 is I²S master: **44.1 kHz frames, 24-bit samples in two 32-bit slots**, BCLK **2.8224 MHz**, MCLK **11.2896 MHz**. Codec BCLK/WCLK are inputs. Use MCLK directly, bypass codec PLL; a starting divider set is NDAC/NADC=1, MDAC/MADC=2, DOSR/AOSR=128, with simple filter-A processing blocks. Check processing-block resource constraints before enabling more codec processing. See [TI configuration guide](https://www.ti.com/lit/an/slaa404c/slaa404c.pdf).

Internal LDOs are nominally **1.77 V** at their highest setting, so use **0.75 V chip common mode**. Select headphone common mode 1.5 V and line output common mode 1.65 V, supplied from LDOIN. The firmware baseline is P1_R1=0x08 (disable weak AVDD/DVDD link), P1_R2=0xA1 (both LDO targets 1.77 V, analogue blocks enabled, AVDD LDO on), P1_R10=0x68 (common-mode choices). These three writes do not constitute a complete codec initialization script. Follow the complete reference, clock, routing, output charging and mute sequence in [TI SLAA557, §§2.9, 3 and register map](https://www.ti.com/lit/ml/slaa557/slaa557.pdf).

Start with valid zero-sample DMA, muted DAC/drivers and zero master gain. Allow reference/headphone capacitors to settle using TI's charging controls before ramping gain. On shutdown, ramp to zero and mute before requesting main power-off. Hard unplug behavior is a bench acceptance test; a firmware mute cannot operate after power disappears.

## MIDI circuit

**Replace HCPL-0601-500E with Everlight H11L1S(TA), C78589**, SMD-6. HCPL's guaranteed 5 mA threshold leaves insufficient receiver margin. H11L1 offers a 1.6 mA maximum turn-on threshold at 5 V and a 60 mA absolute maximum LED current. Its open-collector output supports a pull-up to main 3.3 V. This is a different footprint from the old SO-8. [Everlight H11LX datasheet](https://en.everlight.com/wp-content/plugins/ItemRelationship/product_files/pdf/H11LX.pdf), [JLC listing](https://jlcpcb.com/partdetail/EverlightElec-H11L1S_TA/C78589); recheck orderable assembly stock at BOM release. The catalogue propagation-delay limit is 4 µs versus a 32 µs MIDI bit period; verify actual edges and pulse-width distortion across temperature, minimum loop current and the actual main 5 V range (approximately 4.55–5.39 V). The threshold table is specified at 5 V, so full-range receiver qualification remains a bench requirement.

TRS **Type A** mapping: tip = DIN pin 5/current return, ring = DIN pin 4/current source, sleeve = DIN pin 2/shield. Verify the physical socket terminal numbering against its drawing. [MIDI TRS specification](https://midi.org/specification-for-trs-adapters-adopted-and-released).

- **IN:** ring → **220 Ω, 1%, 0.25 W** → opto pin **1 anode**; pin **2 cathode** → tip. Put **1N4148W C81598** antiparallel across the opto LED: diode cathode to opto anode, diode anode to opto cathode. Pin **6 VCC** → main 5 V, **5 GND** → main ground, **4 open-collector output** → H743 UART RX with **1 kΩ pull-up to main 3.3 V**; local 100 nF between 6/5. Pin **3** unconnected. No enable pin. Sleeve and any metallic jack shell have **no DC connection** to local ground; reserve an unpopulated 100 nF RF coupling option. Maintain isolation around the cable-side traces.
- **OUT:** **Alpha & Omega AO3400A, C20917**, SOT-23 N-channel MOSFET, replaces the second AHCT buffer. Pin **2 source** → ground; **3 drain → 10 Ω, 1%, ≥0.25 W → tip**. Main regulated 3.3 V → **33 Ω, 1%, ≥0.5 W → ring**. H743 UART TX → **220 Ω** → pin **1 gate**; **100 kΩ** gate-to-source pulldown. Sleeve to local ground. This open-drain current sink uses regulated 3.3 V; it does not depend on raw USB voltage. AOS specifies **48 mΩ maximum RDS(on) at VGS=2.5 V**, not merely a low threshold voltage. Require the driven gate to exceed 2.5 V. [AOS datasheet](https://www.aosmd.com/res/data_sheets/AO3400A.pdf), [AOS full-production status](https://www.aosmd.com/products/mosfets/low-voltage-mosfets-12v-30v/ao3400a), [JLC Basic SMT listing](https://jlcpcb.com/partdetail/Alpha_OmegaSemicon-AO3400A/C20917).

Use **31,250 baud, 8-N-1; TXINV=1, RXINV=0 and DATAINV=0**. TXINV compensates the MOSFET inversion: MCU TX idles low, MOSFET off, no loop current. Set TXINV while UART is disabled, preload the GPIO low and avoid an intermediate pull-up/idle-high state when enabling its alternate function. The 100 kΩ pulldown holds the MOSFET off during reset. [ST RM0433, USART_CR2 TXINV](https://www.st.com/resource/en/reference_manual/rm0433-stm32h742-stm32h743-753-and-stm32h750-value-line-advanced-armbased-32bit-mcus-stmicroelectronics.pdf).

The 3.3 V circuit and resistor power ratings follow [MIDI CA-033, Figure 1 and low-voltage details](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf). Require regulated 3.3 V within ±5%. With the standard's 1.9 V receiver-drop assumption, maximum 5% receiver resistance, our 1% resistors and the 48 mΩ switch resistance, calculated minimum current is **4.499 mA** at 3.135 V. This slightly exceeds CA-033's 4.472 mA reference corner. Normal current is around 7 mA with typical receiver drop. Verify temperature effects and interoperability during bring-up; this calculation is not a certification claim.

For a ring-to-sleeve short, the 33 Ω resistor dissipates at most approximately **0.37 W** at 3.465 V and −1% resistance, hence ≥0.5 W before thermal derating. A tip-to-ring short limits drain current to **81.4 mA** through 43 Ω minimum combined resistance; with 48 mΩ RDS(on), switch dissipation is below **0.4 mW**. Even allowing substantial hot resistance increase leaves ample margin. Check resistor thermal derating, the gate drive and actual rise/fall times on the assembled board. This short analysis covers shorts among MIDI contacts and ground; it does not cover arbitrary external voltage applied to the jack.

Validate input isolation, reversed cable, powered/unpowered connections and both 3.3/5 V transmitter compatibility. Optional EMI/ESD parts must not create a DC ground path on MIDI IN.
