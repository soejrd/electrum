# Power budget and part selection

> **Superseded architecture — 30 October 2026.** The previous **2.3 A allocation is superseded**. Recalculate with Seed 5 V input, the selected external headphone amplifier and actual carrier peripherals; keep the existing 1 A LED ceiling and advertised 3 A source policy provisionally. This note is historical evidence, not a measured Seed budget. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

26 October 2026 · [Power architecture](power.md).

## Design allocation

These are **engineering allocations**, not measured consumption or guaranteed maxima of the complete instrument. The selected memory parts are recorded in [memory](memory.md); allocations remain unchanged.

| Main 3.3 V load | Allocation |
| --- | ---: |
| H743 subsystem, including switching-load margin | 700 mA |
| 32 MiB SDRAM | 200 mA |
| 32 MiB NOR | 50 mA |
| USB3300 | 100 mA |
| AIC3204, internal regulators and headphone allowance | 200 mA |
| Remaining main-rail loads/margin | 50 mA |
| **Total main 3.3 V** | **1,300 mA / 4.29 W** |

Use a **2 A** main buck. Separately allocate **80 mA input reserve** for the standby LDO/G0B1/CC/pot/status branch (actual standby design target ≤40 mA), **1.00 A** for the LED/AHCT branch, and **50 mA input** for other losses/uncertainty. G0B1 itself has a 30 mA allowance. The OLED is on main 3.3 V and must fit its remaining-load allocation; the pot/status/CC are standby loads. The 80 mA is an active allocation, not permitted USB suspend consumption.

With assumed buck efficiency ≥85% and 4.35 V at its input after cable/switch losses:

`I_USB ≈ (3.3 × 1.30)/(4.35 × 0.85) + 0.08 + 1.00 + 0.05 = 2.29 A`.

At nominal 5 V the same arithmetic is about 2.14 A. Keep the **3 A advertised source requirement**. The remaining ~0.7 A is not available for arbitrary extra loads: it covers protection tolerances and transients. Firmware startup requires 4.80–5.15 V at the receptacle; shutdown thresholds are 4.70/5.20 V, subject to calibrated sensing and the hardware OVLO tolerance. The 4.35 V buck-input number is conservative budget arithmetic, not the permitted normal operating floor of the 5 V branch. Verify dropout/UVLO and voltage drop across temperature.

The LED allocation replaces the old provisional 2 A reservation. Verify exact LED current and enforce a brightness/current ceiling; begin bring-up at low brightness. If the actual hardware exceeds any allocation, revise it before release. Do not describe 2.29 A as a tested peak or a guaranteed 15 W fit.

## Evidence behind the allocations

- **H743:** ST DS12110 Rev 11 table 119, revision V, 480 MHz/VOS0/LDO, ITCM/DTCM CoreMark and peripherals enabled: 226 mA typical; characterized maximum 550 mA at junction 105°C. I/O switching load is additional. Allocation is 700 mA; actual DSP and thermal behavior still need measurement. [ST, p.215](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf#page=215).
- **SDRAM:** selected W9825G6KH-6: IDD4 maximum 80 mA with outputs unloaded under the specified test conditions. Retain 200 mA for switching load and margin. [Winbond datasheet](https://www.winbond.com.tw/resource-files/w9825g6kh_a04.pdf).
- **NOR:** selected MX25L25645GMI-08G: SDR read/program/erase maximum 25 mA, DTR read maximum 30 mA under specified conditions. Retain 50 mA. Four-byte addressing and storage scheduling require implementation; see [memory and primary sources](memory.md).
- **G0B1:** 64 MHz reduced-code flash execution is 8.6 mA typical; enabled peripherals and GPIO loads add current. Allocate 30 mA for MCU, then budget peripherals separately. [ST, table 28](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf#page=72).
- **Codec:** TI recommends provision for an example 150 mA analogue/LDO-input source with internal blocks enabled, plus digital/I/O loading. Use 200 mA total allocation. [TI, power supply recommendations](https://www.ti.com/lit/ds/symlink/tlv320aic3204.pdf#page=44). USB3300's 100 mA allocation is a planning reserve, not a cited maximum.

## Selected power IC baseline

| Function | Exact part | C-number | JLC stock / available order qty |
| --- | --- | --- | --- |
| CC detection | TUSB320LAIRWBR | C132554 | 2,909 / 2,828; Standard only |
| Combined main switch/protection | TPS259470ARPWR | C3662799 | 3,365 / 3,202 |
| Main 3.3 V / 2 A buck | AP63203WU-7 | C780769 | 6,606 / 3,351 |
| Standby 3.3 V / 150 mA LDO | TI TLV70433DBVR | C94917 | 106,884 / 106,465 |

Live public JLCPCB pages checked 26 October 2026; all list SMT assembly, the last three Economic and Standard. Inventory is not reserved. Match manufacturer, not only the printed part name: same-named third-party LDOs are not automatic substitutes.

Assembly pages: [CC](https://jlcpcb.com/partdetail/TexasInstruments-TUSB320LAIRWBR/C132554), [eFuse](https://jlcpcb.com/partdetail/TexasInstruments-TPS259470ARPWR/C3662799), [buck](https://jlcpcb.com/partdetail/DiodesIncorporated-AP63203WU7/C780769), [LDO](https://jlcpcb.com/partdetail/TexasInstruments-TLV70433DBVR/C94917).

The TPS259470A combines enable/switching, adjustable OVLO, active current limiting, reverse-current blocking and controlled inrush; its response is auto-retry. G0B1 must latch a detected fault off in firmware if repeated reboots are undesirable. It has **FLT/AUXOFF, not the PG/PGTH pins of other variants**. Exact current-limit/UVLO/OVLO resistors, timing capacitors and fault policy remain to calculate. Set worst-case main current limit plus the unswitched branch below 3 A; a nominal 3 A setting is not sufficient. [TI device comparison and specifications](https://www.ti.com/document-viewer/TPS25947/datasheet).

AP63203 is fixed 3.3 V/2 A, 1.1 MHz PWM/PFM, input ≥3.8 V; choose inductor/capacitors and verify transients, efficiency, thermal performance and noise with the actual layout. [Diodes datasheet](https://www.diodes.com/datasheet/download/AP63200-AP63201-AP63203-AP63205.pdf). TLV704 tolerates up to 24 V input, useful upstream of the main eFuse, but has significant dropout: validate minimum-input operation at the allocated load and temperature. It is not an input surge clamp. [TI LDO](https://www.ti.com/lit/ds/symlink/tlv704.pdf).
