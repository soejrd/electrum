# MCU package and memory source check

> **Superseded architecture — 30 October 2026.** These H743 package checks remain historical references. The current main engine is a header-mounted Seed Rev5; use its header reservation/source checks instead of these package-pin conclusions. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

Checked 26 October 2026. Primary-source evidence for the hardware architecture review; this note does not freeze the PCB or pin assignment.

## STM32H743 package choice

ST's **DS12110 Rev 11 (January 2026)**, Table 2, page 22, footnote 1 says: “SDRAM is not available on the LQFP100 or TFBGA100 packages.” [Datasheet](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf#page=22)

| Candidate | Package/body | External SDRAM conclusion |
| --- | --- | --- |
| STM32H743VIT6 | LQFP100, 14 × 14 mm | Unavailable through FMC |
| STM32H743ZIT6 | LQFP144, 20 × 20 mm | Supported; allocate the complete SDRAM bus before selection |
| STM32H743IIT6 | LQFP176, 24 × 24 mm | Supported; more routing/I/O room |

The revision history explicitly records removal of the old LQFP144 SDRAM exclusion in **Rev 10, 30 March 2023**. Older datasheets and forum answers repeating that exclusion are obsolete. Table 9 remains the authority for the eventual bus width and simultaneous peripheral pin allocation. [Revision history, page 355](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf#page=355)

The family provides up to 480 MHz with double-precision FPU and DSP instructions; 480 MHz requires **silicon revision V**. [Features and Table 2](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf#page=1)

## USB qualification

H743 integrates **12 Mbit/s full-speed PHYs**. **480 Mbit/s high-speed requires an external ULPI PHY**; the HS-capable controller alone does not provide an integrated HS PHY. Section 3.40 describes the 12-signal ULPI connection. USB Audio format/channel-count feasibility still needs a bandwidth and firmware check. [DS12110, section 3.40, page 52](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf#page=52)

## STM32H7A3 serial-memory alternative

H7A3 offers Cortex-M7 at **280 MHz**, up to **2 MB flash** and approximately **1.4 MB RAM**. Its OCTOSPI supports serial PSRAM/NOR and HyperRAM/flash formats. However, the family headline of two OCTOSPI interfaces must not be applied blindly to each package: Table 1 lists the **STM32H7A3VIT/VGT LQFP100 with one OCTOSPI interface**. [DS13195 Rev 8, features and Table 1, pages 1 and 7–10](https://www.st.com/resource/en/datasheet/stm32h7a3ig.pdf#page=7)

Inference: this is a useful smaller-pin-count candidate when external serial RAM matters more than maximum CPU clock. Before adoption, assign the specific RAM and flash devices to the available bus, verify memory-mapped read/write support and contention, and benchmark the actual DSP workload. Shared serial RAM/flash bandwidth is not equivalent to independent SDRAM and QSPI buses.

## Daisy reference hardware

The **original Daisy Seed** documentation specifies 480 MHz Cortex-M7, 96 kHz/24-bit stereo audio hardware, 64 MB RAM, 8 MB flash, and 31 GPIO. [Original Seed hardware docs](https://docs.daisy.audio/hardware/Seed/)

The current **Seed3** documentation specifies 480 MHz Cortex-M7, 192 kHz/32-bit stereo audio hardware, 65 MB RAM, 8 MB flash, 31 GPIO, and USB-C. It retains the original Seed pinout/footprint. These audio-hardware capabilities do not establish USB Audio bandwidth or sustained application performance. [Seed3 hardware docs](https://docs.daisy.audio/hardware/Seed3/)

Daisy also distinguishes 1 MB and 65 MB memory variants: the former omits the external 64 MB SDRAM while retaining 8 MB flash. Identify the actual owned board/revision before using it as the RAM budget reference. The owner confirmed that “DCC” meant Daisy Seed and that the other owned board is Teensy 4.1; the Seed revision is still unconfirmed. [Manufacturer memory guide](https://daisy.audio/pages/memory-what-is-the-difference)
