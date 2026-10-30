# MCU pin and clock plan

> **Superseded architecture — 30 October 2026.** The H743 half of this plan and **pin-map.csv are superseded**, not a Seed header map. Use the physical-pin reservations in the new carrier plan. Keep the G0 half as a starting point, subject to power-domain review; its USART2 now connects to Seed D13/D14. The shared external oscillator, FMC, QSPI, SAI and ULPI allocations below do not belong on the Seed carrier. Seed firmware clocks/sample rate need separate qualification. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md) · Allocated 26 October 2026.

This is the schematic baseline for **STM32H743IIT6/LQFP176** and **STM32G0B1RCT6/LQFP64**. The complete pad/net/function/AF list is [pin-map.csv](pin-map.csv). Package presence, alternate functions and duplicate pads were checked against ST's package and GPIO definitions; routing, timing and physical operation still need verification. No GPIO expander is required. Preserve this allocation when drawing the schematic; changes require checking both MCUs together.

## H743 allocation

Numbers below are MCU GPIOs; physical package pads and AF numbers are in the CSV.

| Interface | Allocation |
| --- | --- |
| FMC SDRAM A0–A12 | PF0–PF5, PF12–PF15, PG0–PG2, in order |
| FMC SDRAM DQ0–DQ15 | PD14, PD15, PD0, PD1, PE7–PE15, PD8–PD10, in order |
| SDRAM BA0/BA1; LDQM/UDQM | PG4/PG5; PE0/PE1 |
| SDRAM CKE/CS#/WE#/RAS#/CAS#/CLK | PH2/PH3/PH5/PF11/PG15/PG8 |
| QSPI bank 1 IO0/IO1/IO2/IO3; CLK/CS# | PF8/PF9/PF7/PF6; PF10/PG6 |
| SAI1 A MCLK/FS/SCK/SD; B SD | PE2/PE4/PE5/PE6; PE3 |
| USB HS ULPI D0–D7 | PA3, PB0, PB1, PB10, PB11, PB12, PB13, PB5 |
| ULPI CLK/STP/DIR/NXT | PA5/PC0/PI11/PH4 |
| Panel USART1 TX/RX | PB14/PB15, crossed to G0 USART2, initial 230,400 baud |
| MIDI UART4 TX/RX | PC10/PC11, 31,250 baud |
| Codec I²C1 SCL/SDA | PB8/PB9, pull-ups to main 3.3 V |
| Codec RESET# / PHY RESET | PG10 active low / PG11 active high |
| HSE external clock / unused OSC_OUT | PH0 / PH1 |
| Recovery | PA13 SWDIO, PA14 SWCLK, NRST pad 31, BOOT0 pad 166 |

FMC uses **AF12**; ULPI uses **AF10**; SAI1 uses **AF6**. QSPI deliberately mixes AF9/AF10 as specified in the CSV. SDRAM is controller bank 1, x16, four internal banks, 13 row bits and 9 column bits. Keep both memory buses entirely on the main PCB. PH2/PH3/PH5 avoid the ULPI STP conflict on PC0; PI11/PH4 also avoid assigning the package's PC2_C/PC3_C analogue-switch paths.

SAI1 A is the stereo master transmitter; B is the internally synchronized receiver. Only A exports BCLK/LRCLK/MCLK; codec DIN receives PE6 and codec DOUT drives PE3. Use I²S framing, two 32-bit slots with 24 valid bits per sample. The codec is a clock slave. Do not enable Ethernet, SDMMC, LTDC or other competing AFs on these pins.

Reserve DMA1 streams 0/1 for SAI1 A/B, 2/3 for USART1 RX/TX, 4/5 for UART4 RX/TX, 6/7 for I²C1 RX/TX. DMA2 stream 0 is available for QSPI transfers; select each peripheral request through DMAMUX. USB uses its own controller DMA. Put peripheral DMA buffers in DMA-accessible SRAM, not DTCM; define MPU/cache policy and cache-line-aligned ownership before enabling caches. External memory capacity alone does not make a buffer DMA-safe.

Connect every power/reference pin according to ST's LDO supply scheme, including VDD33_USB, PDR_ON, VBAT and both VCAP pins. These are not free GPIOs. Feed H743 VBAT from main 3.3 V; no backup battery is selected. Keep BOOT0 low by default and expose recovery access. SWD headers must reference their target rail and must not power an off domain.

## G0B1 allocation

The panel runs from **standby 3.3 V**; OLED, LED buffer and H743 belong to switched main power. The passive master pot uses standby 3.3 V, matching the G0 ADC reference; its approximately 0.33 mA load is included in standby.

| Function | Allocation |
| --- | --- |
| Matrix rows 1–5 | PC0, PC3, PC4, PC5, PC9 |
| Matrix columns 1–9 | PD0–PD6, PD8, PD9 |
| Encoder A/B pairs 1–9 | PC1/PC2; PA5/PA6; PA7/PA9; PA10/PA11; PA12/PA15; PB0/PB1; PB2/PB3; PB4/PB5; PC6/PC7 |
| Encoder 9 push | PC8 |
| OLED I²C1 SCL/SDA | PB6/PB7, AF6; main-rail pull-ups |
| CC-controller I²C2 SCL/SDA | PB10/PB11, AF6; standby-rail pull-ups |
| H743 USART2 TX/RX | PA2/PA3, AF1, initial 230,400 baud |
| LED timer output | PA8, TIM1_CH1 AF2 |
| Pot / VBUS / main-3.3 V ADC | PA0 IN0 / PA1 IN1 / PA4 IN4 |
| CC interrupt / eFuse fault | PF1 EXTI1 / PF0 EXTI0 |
| eFuse AUXOFF status / main request | PC10 input / PB12 output |
| Rocker ON# / rear red LED | PC13 input / PB13 output |
| Recovery | PA13 SWDIO, PA14 SWCLK/BOOT0, PF2 NRST |
| Unallocated GPIOs | PC11, PC12, PC14, PC15, PB8, PB9, PB14, PB15 |

Keep PA9/PA10 on their normal pads 37/42 and PA11/PA12 on 43/44; **do not enable the PA9–PA12 remap**. Disable unused UCPD dead-battery pull-downs before reading these encoder pins. Keep PF2 configured as NRST; use option-byte boot configuration that preserves SWD recovery. With no external clock or panel USB, PF0/PF1 can serve the fault/interrupt inputs.

Scan encoder contacts and the matrix from a periodic TIM6 interrupt; reserve TIM1 for LED PWM/DMA. Initial scheduling target: encoder sampling at 4 kHz and one row per tick, giving 800 complete matrix scans/s. Debounce buttons separately. Reserve DMA1 channel 1 for TIM1_UP→CCR1, channels 2/3 for USART2 RX/TX and 4/5 for OLED I²C1 TX/RX; CC I²C2 may use bounded interrupt transfers. At a 64 MHz timer clock, 80 ticks give the nominal 800 kHz LED bit rate; derive high times and reset interval from the selected LED datasheet including HSI tolerance.

Use standby pull-ups for contacts, but **no standby pull-up or push-pull high into the main domain**. Configure G0 USART2 TX as AF open-drain with its pull-up on main 3.3 V; receive the main TX without a standby pull-up. Keep OLED pins open-drain and LED data low while main power is off. Reconfigure inactive-domain pins before power-off and before enabling main power. Test off-state injection with firmware halted/reset as well as running. Divider/filter values and rail sequencing are in the support-circuit plan.

PC13–PC15 have limited drive and RTC-domain reset behavior. Keep PC13 as rocker input and PC14/PC15 unused. Use ordinary GPIOs **PB12 for main enable** and **PB13 for the red LED**, so a core reset returns main enable to its hardware pull-down rather than relying on an RTC-domain output.

## Clock baseline

Select **YXC OT322524MJBA4SL, C717686**, a 24 MHz CMOS oscillator in SMD3225-4P. Supply it from main 3.3 V, fit 100 nF local decoupling, hold OE high, and feed its output to **H743 PH0 in HSE bypass mode** and **USB3300 XI/pad 28**. Leave H743 PH1 and PHY XO/pad 27 unconnected. No crystal load capacitors, separate PHY crystal, MCO clock dependency or G0 crystal are required in this baseline.

Confirm the exact supplied oscillator’s allowed supply tolerance against the buck’s 3.3 V tolerance before ordering. The oscillator is specified for a **15 pF total load**: both input capacitances plus pads/traces must fit together. USB3300 lists XI at 3 pF typical, not a guaranteed maximum. Keep this clock tree short; provide source-series resistor footprints and verify edges, duty cycle and load on the actual layout. Do not call the two-load fanout electrically qualified until that check passes. The selected 45–55% duty-cycle CMOS source meets the PHY's nominal duty-cycle requirement; tolerance/temperature/aging must fit its ±500 ppm total frequency budget. C717686 listed 11,437 stock / 11,267 orderable, Economic and Standard SMT assembly on 26 October 2026; stock is not reserved.

| Clock | Calculation from 24 MHz | Baseline |
| --- | --- | --- |
| H743 PLL1 | M=3, N=120, P=2 | 480 MHz CPU, **rev V + VOS0** only |
| HCLK / APB | CPU ÷2 / HCLK ÷2 | 240 / 120 MHz; validate timer prescaler policy |
| PLL2/FMC | M=3, N=50, R=2 | 200 MHz FMC kernel; SDRAM divider 2 → **100 MHz maximum** |
| QSPI | PLL2 R / prescaler | Start 25 MHz; qualify 50 MHz before increasing |
| PLL3/SAI1 | M=5, N=94, FRACN=655, P=10 | 45.15837890625 MHz kernel |
| SAI MCLK / BCLK / LRCLK | kernel ÷4 / MCLK ÷4 / BCLK ÷64 | 11.2895947266 MHz / 2.8223986816 MHz / 44,099.9794 Hz |
| USB3300 | Its internal PLL from 24 MHz | PHY exports **60 MHz** ULPI clock to PA5 |
| G0 | Internal HSI16; PLL M=1, N=8, R=2 | 64 MHz CPU/timers, no external oscillator |

The audio divider error is approximately **−0.47 ppm**, plus oscillator error; USB audio feedback must follow the actual audio clock. Configure SAI master-clock generation for the stated divide-by-four path (MCKDIV=2 with the applicable RM0433 divider convention), and verify MCLK/BCLK/LRCLK on the scope. Clock arithmetic does not establish analogue noise/jitter performance. Configure PLL input/VCO ranges, flash latency, LDO and VOS-ready sequencing before switching clocks; reject or reduce speed for an older MCU revision. Start SDRAM at a lower clock, then program/verify timings and refresh for its actual clock before using 100 MHz. G0 UART and LED timing must tolerate internal HSI accuracy.

Hold USB3300 RESET **high** at startup using a main-rail pull-up; release it only after rail/reference clock stabilization and the datasheet reset interval. The MCU starts on its internal oscillator and does not depend on PHY CLKOUT to boot. Bring the codec out of RESET# only with its supplies and serial clocks valid. No LSE crystal or battery-backed RTC is selected.

## Verification and sources

Before PCB release: import the exact package configuration into CubeMX, cross-check the schematic symbol against every CSV pad, check power/debug/boot pins, examine DMA request selection, and calculate peripheral timings. Before accepting the board: test memory over the full address space, including the NOR 16 MiB boundary; scope all clocks; verify MIDI baud and simultaneous controls/audio/USB; measure power-off leakage and reset behavior. The allocation passes a static pin check, not a schematic/ERC or hardware test.

Primary mapping sources: ST [H743 package XML](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/master/mcu/STM32H743IITx.xml), [H7 AF definitions](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/master/mcu/IP/GPIO-STM32H747_gpio_v1_0_Modes.xml), [G0B1 package XML](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/master/mcu/STM32G0B1R%28B-C-E%29Tx.xml), [G0 AF definitions](https://github.com/STMicroelectronics/STM32_open_pin_data/blob/master/mcu/IP/GPIO-STM32G0Bx_gpio_v1_0_Modes.xml). These were fetched together on 26 October 2026; the H743 XML explicitly selects the shared H747 GPIO table.

Electrical/clock references: ST [DS12110 rev 11](https://www.st.com/resource/en/datasheet/stm32h743zi.pdf), [RM0433](https://www.st.com/resource/en/reference_manual/dm00314099.pdf), [DS13560 rev 6](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf), [RM0444](https://www.st.com/resource/en/reference_manual/rm0444-stm32g0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf); Microchip [USB3300 sections 5–7](https://ww1.microchip.com/downloads/aemDocuments/documents/UNG/ProductDocuments/DataSheets/00001783C.pdf); YXC [YSO110TR oscillator family](https://www.yxc.hk/uploadfiles/2025/08/YXC-YSO110TR.pdf), [exact ordering-code correspondence](https://static.chipdip.ru/lib/813/DOC059813517.pdf); [C717686 assembly listing](https://jlcpcb.com/partdetail/C717686).
