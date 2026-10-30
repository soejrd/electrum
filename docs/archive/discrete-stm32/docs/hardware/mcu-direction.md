# MCU architecture review — 26 October 2026

> **Superseded architecture — 30 October 2026.** The owner now selects **Daisy Seed revision 5 on carrier headers** for the main engine. Retain G0B1 for panel/power management. The earlier H743/AIC3204/USB3300 architecture below is historical. The owner accepts stereo USB audio/MIDI over Seed Full Speed USB, retiring sixteen-channel USB recording. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md)

## Selected architecture — owner follow-up, 26 October 2026

The owner requests a firm component choice with useful engineering headroom rather than continued cost-minimizing shortlists. **Select STM32H743IIT6 (LQFP176) for audio/sequencing and STM32G0B1RCT6 (LQFP64) for the panel.** Raspberry Pi 4B and Pico 2 leave the production architecture. Owned **Daisy Seed and Teensy 4.1** remain development/reference platforms.

| Function | Selected design baseline | Reason |
| --- | --- | --- |
| Audio/sequencer MCU | **STM32H743IIT6**, 480 MHz Cortex-M7, 2 MB flash, about 1 MB internal RAM, LQFP176 | Double-precision FPU, DSP support and external-memory interface. Choose the larger package for pin margin with SDRAM, ULPI USB, codec and storage; it is not faster than the smaller H743 packages. Require revision V for 480 MHz operation. |
| Panel MCU | **STM32G0B1RCT6**, 64 MHz Cortex-M0+, 256 KB flash, 144 KB RAM, LQFP64 | More firmware/RAM headroom than C071 while retaining a practical soldered package and enough room for the planned panel signals. |
| Computer USB PHY | **Microchip USB3300**, external ULPI High Speed PHY | Provision 480 Mbit/s USB hardware for multitrack capture; specify its clock, power, reset and routing in the schematic. QFN32 package requires a suitable assembly process. |
| External memory capacity | **32 MiB SDRAM + 32 MiB QSPI NOR** design baseline | Separate DSP/sample working memory from persistent storage. Use W9825G6KH-6 x16 SDRAM and MX25L25645GMI-08G NOR; see [memory](memory.md) for order codes and integration. |
| USB recording | **16 mono track channels**, intended 44.1 kHz/24-bit | Supersedes the earlier 16-stereo-track/32-channel requirement. Physical master/headphone output remains stereo. |

Sources: [ST H743II](https://www.st.com/en/microcontrollers-microprocessors/stm32h743ii.html), [H743 datasheet](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf), [ST G0B1RCT6](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf), [Microchip USB3300](https://www.microchip.com/en-us/product/USB3300).

This settles the processor/PHY architecture so power and audio design can proceed. Benchmarks validate implementation capacity and guide optimization; they are no longer a prerequisite to choosing between the old MCU shortlist. A completed simultaneous pin map, schematic review and workload testing are still required before PCB manufacture. No MCU benchmark or guaranteed end-to-end channel-count result is implied by component selection. Actual purchase prices have not been established; the owner's roughly EUR 10 MCU comment expresses willingness to pay for margin, not a verified unit quote or strict price cap.

## Assembly and sourcing refinement — 26 October 2026

**Owner requirement: use SMD PCB assembly.** Hand-solderability is no longer a component/package selection constraint. Keep the selected H743IIT6 LQFP176; assembly availability alone does not justify changing its architecture. QFN parts such as USB3300 can be factory assembled. All final BOM items require exact manufacturer order codes, supplier C-numbers, matching footprints and assembly-service checks.

Replace the previously selected **STM32G0B1RET6 (512 KB flash)** with **STM32G0B1RCT6 (256 KB flash), C3034735**. Both retain 64 MHz Cortex-M0+, 144 KB RAM and LQFP64. This preserves substantial panel memory margin over C071 while addressing actual assembly inventory. Firmware must target the correct flash size; validate the exact device pin/alternate-function map before schematic release.

Live public-page check on 26 October 2026: JLCPCB RET6 **C2829307** showed **0 stock / pre-order**. RCT6 **C3034735** showed **295 stock**, **242 available order quantity**, **SMT Assembly**, **Economic and Standard**, Extended. LCSC separately showed **199 stock** for C3034735. These are separate inventory pools and a dated snapshot, not reserved parts or guaranteed order availability. [JLCPCB RCT6](https://jlcpcb.com/partdetail/STMicroelectronics-STM32G0B1RCT6/C3034735), [LCSC RCT6](https://www.lcsc.com/product-detail/C3034735.html), [JLCPCB former RET6](https://jlcpcb.com/partdetail/STMicroelectronics-STM32G0B1RET6/C2829307).

## Why an M7 is credible, and what still needs proving

The requirements are 16 active drum voices, two filters and drive per track, shared delay/reverb, master drive/compressor, and eventually samples. Sequencing and the monochrome UI are plausible MCU workloads. The full DSP graph is the capacity question: the existing two-track demo and short Pi load tests do not prove MCU capacity.

The H743 offers up to 480 MHz, double- and single-precision FPU, DSP instructions, 2 MB internal flash and roughly 1 MB of RAM split across memory domains. It has no MVE/Helium; no custom vector hardware is needed to use it. These features make it a sensible candidate, not a guarantee of 16 worst-case voices plus effects. [ST H743 product](https://www.st.com/en/microcontrollers-microprocessors/stm32h743vi.html), [datasheet DS12110](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf), [Arm Helium](https://www.arm.com/technologies/helium).

Real-time development trades Linux/OS configuration for clock setup, DMA, interrupt deadlines, linker placement and cache coherency. Keep audio callbacks free of allocation, file access, flash erase/program and blocking UI/USB work. DMA buffers must use accessible SRAM with a deliberate cache policy; do not assume DTCM is ordinary peripheral-DMA memory. See the [ST cache/DMA guidance](https://www.st.com/resource/en/application_note/an4839-level-1-cache-on-stm32f7-series-and-stm32h7-series-stmicroelectronics.pdf).

## Alternatives considered (not the selected baseline)

| Candidate | Assessment for this instrument |
| --- | --- |
| H743VIT6, LQFP100 | Strong synthesis candidate, but the package does **not** expose the SDRAM interface. Choose only after proving a RAM budget or validating another memory arrangement. |
| H743ZIT6, LQFP144 | Viable SDRAM option, superseded by LQFP176 to retain more pin margin for ULPI and storage. |
| H743IIT6, LQFP176 | **Selected.** More pin margin for SDRAM, USB HS PHY, codec and storage. Larger 24 × 24 mm body is accepted for this headroom. |
| H750 / Daisy Seed | Best owned STM32 prototype. H750 has only 128 KB specified internal flash, so Daisy's external memory/boot setup must not be confused with H743's 2 MB internal flash. Check the actual Seed revision and fitted SDRAM. |
| H7A3 | Alternative if serial RAM and internal RAM matter more than maximum clock: 280 MHz, about 1.4 MB RAM and OctoSPI. Validate exact package, memory device and throughput; it is not a drop-in faster H743. |
| Teensy 4.1 | Owned portability/benchmark platform: NXP i.MX RT1062 Cortex-M7, 600 MHz, 1 MB RAM, 8 MB flash, optional RAM expansion. Same core family does not make peripheral drivers, memory placement or timing interchangeable with STM32. |

Package evidence and further primary sources: [MCU source check](mcu-source-check.md), [Teensy 4.1](https://www.pjrc.com/store/teensy41.html), [H750 specified internal flash](https://www.st.com/en/microcontrollers-microprocessors/stm32h750vb.html), [H7A3 family](https://www.st.com/en/microcontrollers-microprocessors/stm32h7a3-7b3.html). For H743's 480 MHz operation, require the applicable silicon revision V and datasheet supply/clock conditions. A faster or dual-core part is not required without evidence that the simpler candidate misses the workload.

## Flash, RAM and samples

Treat these as separate budgets:

- **Internal flash:** executable firmware, constants and small fixed resources. Measure the cross-linked binary and table sizes before deciding 2 MB is insufficient.
- **External QSPI NOR:** the selected **32 MiB / 256 Mbit** capacity baseline for assets, samples and persistent data. This does not supply writable delay/reverb working memory. NOR writes/erases need scheduling and power-loss-safe saves. Selected MX25L25645GMI-08G runs at 3.3 V; validate four-byte addressing, endurance budget and throughput; see [memory](memory.md).
- **RAM:** voice state, DSP buffers, pattern state, queues, stacks and streaming buffers. A 1 MB headline is not one freely interchangeable block.
- **External SDRAM:** the selected **32 MiB** capacity baseline for effects and future sampling; use W9825G6KH-6 x16 at 3.3 V; bus allocation/timing remain schematic work. Daisy capacity must not mask a custom board with less RAM.
- **microSD:** consider for user sample libraries and projects beyond fixed NOR capacity. It adds pins and software; concurrent sample streams require prefetch buffers and latency tests.

Derived sizes at the current **44.1 kHz** contract: one second of stereo float32 delay uses `44,100 × 2 × 4 = 352,800 bytes` (about 345 KiB), before reverb, voices and application state. One second of mono 16-bit PCM uses 88,200 bytes; 32 MiB stores about 380 seconds of that format before filesystem/metadata overhead (about 190 seconds stereo). These are capacity examples, not agreed delay lengths or sample-library requirements.

## Panel MCU, pin budget and display

**Select G0B1RCT6 in LQFP64:** 64 MHz, 256 KB flash and 144 KB RAM. C071RBT6 (48 MHz, 128 KB flash, 24 KB RAM) was a credible smaller option, but the owner's preference for memory/firmware margin resolves this in favour of G0B1. C071 is no longer the production selection. [G0B1 datasheet](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf), [selected assembly part](https://jlcpcb.com/partdetail/STMicroelectronics-STM32G0B1RCT6/C3034735).

Provisional signal count, preserving the existing 5×9 matrix and separate encoder-9 push:

| Function | Signals |
| --- | ---: |
| Nine encoder A/B pairs | 18 |
| Button matrix, including eight encoder pushes | 14 |
| Encoder-9 push | 1 |
| SSD1309 I²C | 2 |
| WS2812 data | 1 |
| Audio-MCU UART link | 2 |
| Master pot, internal ADC | 1 |
| SWD | 2 |
| Subtotal | **41** |
| Optional panel USB / panel MIDI / rocker sense + power command | **2 / 2 / 2** |

This count is not a pin assignment. Reserve reset, boot, clock and service access and resolve alternate-function conflicts. LQFP64 gives useful margin over a tight LQFP48 design. The MCP23017 is removed while **keeping the diode matrix**; expander removal does not mean every switch needs a dedicated MCU pin. The baseline uses G0B1’s internal ADC instead of ADS1115; verify noise and volume resolution on hardware.

The selected 128×64 OLED needs **1,024 bytes** per framebuffer. `simulator/display/source.c` is already freestanding integer C and can be reused with an SSD1309 driver. At 400 kHz I²C, a full frame takes at least `1024 × 9 / 400000 ≈ 23 ms`, excluding commands and addressing. Schedule refresh asynchronously, provisionally 20–30 fps or dirty pages, while scanning controls independently. A larger display would need a new budget. Drive WS2812 with timer/DMA or another nonblocking peripheral method; retain the 5 V logic buffer.

Select two MCUs to keep panel scanning, LED/display timing and UI firmware separate from the audio callback workload. H743 owns the musical application, sequencing, audio and computer USB; G0B1 scans the panel and renders display state over the inter-MCU link. This is a deliberate separation of responsibilities, rather than a hardware requirement of Cortex-M7.

## Codec, USB, power and programming consequences

**Selected codec: TLV320AIC3204IRHBR (C24109)**, with integrated ADC/DAC and separate line/headphone drivers, connected to H743 over SAI/I²S + I²C. All physical outputs carry the same stereo mix; independent cue is excluded. Codec and jacks share the separate audio I/O PCB. The [audio document](audio.md) owns the circuit requirements, master-volume behavior and remaining analogue checks; the Waveshare board is retired.

The selected computer interface is **H743 USB HS controller + USB3300 ULPI PHY**, with composite USB audio/MIDI firmware still to implement. H743's internal PHYs provide Full Speed only. The owner has reduced recording to **16 mono track channels**, superseding the earlier 32-channel ambition. At 44.1 kHz/24-bit, capture alone is `16 × 44,100 × 24 = 16,934,400 bit/s`, beyond Full Speed's 12 Mbit/s before protocol overhead. Even packed 16-bit capture produces 1,411.2 bytes per millisecond, exceeding a single FS isochronous endpoint's 1,023-byte/frame payload. Reducing tracks to mono therefore does not remove the HS requirement for the intended stream.

Retain stereo internal mixing and physical line/headphone outputs; expose one mono stem per track to USB, preferably before stereo panning/FX, with precise tap points and shared-FX capture policy to define in the audio routing design. Do not silently fold the entire instrument to mono. Stereo USB playback and any additional capture channels require a later descriptor/buffer/bandwidth budget; 32 capture channels are no longer acceptance scope. USB HS bandwidth is ample for the selected raw stream, but clock synchronization, feedback, firmware scheduling and sustained host capture still need validation. USB-C alone implies neither HS nor PD. [ST DS12110 USB section](https://www.st.com/resource/en/datasheet/stm32h743vi.pdf), [USB3300](https://www.microchip.com/en-us/product/USB3300).

ST ROM USB DFU uses the internal Full Speed interface on PA11/PA12, not the selected external USB3300/ULPI path. Updates through the shared port therefore require a custom USB/ULPI bootloader. Keep SWD/reset access for initial programming and recovery; no second USB port is selected. See [ST AN4936, bootloader interface table](https://www.st.com/resource/en/application_note/an4936-migrating-applications-from-stm32f7-to-stm32h743h753-mcus-stmicroelectronics.pdf).

The selected port direction is now **one USB-C power/data port**, with **5 V / 3 A source capability** as the initial full-operation requirement and a rear red insufficient-power LED. G0B1 supervises a small standby rail and switched main power; see [power](power.md) for CC detection, budgeting and shutdown. No PD higher voltage is required in the baseline. Whole-device load, exact regulators/protection and low-current/suspend behavior remain unverified; persistent writes and codec mute still need power-loss handling.

## Software migration and acceptance

The reusable boundary already exists: `firmware/src/md_voice_instance.*` wraps caller-owned voice state without SuperCollider or filesystem access. Reference voices use double precision in places; preserve those semantics for the first port and benchmark before changing arithmetic. Eleven voices are wrapped today; table dependencies for the remaining machines remain documented in the dependency audit.

SuperCollider UGens, `MDSequencer.sc`/`MDTwoTrack.sc`, JACK/ALSA, Python/browser transport and Linux persistence do not run unchanged as MCU firmware. Port the sequencing/application behavior into portable C/C++; retain the existing desktop runtime as a reference and keep the shared C display renderer. This is a runtime migration, not a board substitution.

Next experiment:

1. Identify Seed revision, codec, fitted memory and current audio-rate support. Keep 44.1 kHz as the intended engine contract; any temporary 48 kHz bench run must be labelled and must not establish 44.1 kHz acceptance.
2. Run one existing C voice through Daisy audio DMA/callbacks, then 16 worst-case simultaneous voices and the proposed filter/drive/FX graph. Exercise triggers, retriggers, p-locks, pattern transitions and ringing tails.
3. Record worst-case callback cycles, deadline misses, stack/high-water usage, static RAM, code/tables and external-memory traffic. At 44.1 kHz, 64 frames allow 1.451 ms per callback. A proposed engineering target is peak load below 70% of that deadline under the integrated workload; this margin is not an existing measured result.
4. Add panel scanning/display/LED activity, USB audio/MIDI and concurrent storage activity; test dropout-free operation and power consumption. Validate the desired USB channel count separately.
5. Cross-check core behavior on Teensy 4.1. Use the selected H743IIT6/G0B1RCT6/USB3300 and 32 MiB RAM + 32 MiB NOR baseline to complete the pin/clock map, selected memory interfaces, AIC3204 support circuit and power schematic. Validate all of these before PCB manufacture; reopen the processor decision only if concrete integration or performance evidence requires it.

No electronics, firmware implementation, EasyEDA project or existing Pi benchmark has been changed by this review.
