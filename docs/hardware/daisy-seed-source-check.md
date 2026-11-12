# Seed Rev5 references

Checked 30 October 2026. These sources support the current carrier; circuit choices live in their owning documents.

| Topic | Evidence / implication |
| --- | --- |
| Revision | Rev5 / Seed 1.1 uses WM8731. The newer local Daisy_Seed_datasheet.pdf includes later Rev7 codec details; use the [Rev5 v1.0.5 drawing](../../reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf) for this module. |
| Audio | Rev5 PDF page 18: 2.2 µF input/output coupling, 47 kΩ output bleeds, 100 Ω output series resistors. Carrier connections are in [audio.md](audio.md). |
| Headers/mechanics | Rev5 datasheet pin tables and landing pattern; check actual module orientation/socket height. Physical header pins are not MCU package pad numbers. |
| Codec control | Revision-aware [libDaisy Seed initialization](https://github.com/daisyaudio/libDaisy/blob/master/src/daisy_seed.cpp) selects internal I²C2 PH4/PB11 for Rev5; exposed PB8/PB9 are not that internal bus. |
| USB | Both exposed interfaces use Full Speed electrical links. Onboard micro-USB and header PB14/PB15 belong to separate controllers; never parallel their data pairs. Selected carrier uses onboard micro-USB. [ST H750 datasheet](https://www.st.com/resource/en/datasheet/stm32h750xb.pdf), [official USB MIDI example](https://github.com/electro-smith/DaisyExamples/blob/master/seed/USB_MIDI/USB_MIDI.cpp). |
| Memory/boot | H750 specified internal flash is 128 KiB; Seed adds SDRAM and QSPI. Firmware/assets/saves share a deliberate flash budget. [DaisyBootloader](https://github.com/daisyaudio/DaisyBootloader/blob/main/README.md) describes external image layout and execution modes; see [memory.md](memory.md). |
| Sample rate | Standard libDaisy exposes 48/96 kHz settings; the existing DSP reference is 44.1 kHz. Owner selected 44.1 kHz on 12 November 2026; custom clock/codec qualification remains open, not evidence for another codec. See [memory/runtime](memory.md). |

The Rev5 PDF is manufacturer-authored and was retrieved from [Electrokit](https://www.electrokit.com/upload/product/41020/41020659/Daisy_Seed_datasheet_v1.0.5.pdf). The [current vendor Seed page](https://docs.daisy.audio/hardware/Seed/) is useful for platform context but may link later-revision drawings.

Source specifications and circuit calculations are not bench measurements. Qualify the assembled carrier through the checks in the schematic plan and circuit documents.
