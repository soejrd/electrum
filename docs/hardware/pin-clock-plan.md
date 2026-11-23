# Draft carrier and panel pin plan

30 October 2026 · [Architecture](../../hardware.md)

Reservations only, not a released schematic map. The [package-pad CSV](pin-map.csv) contains **G0B1 only**. Power source/fault/indicator assignments follow power.md. Software standby uses existing G0 PB12 eFuse control, panel UART and encoder push inputs; no extra GPIO is allocated. See [power behavior](power.md#software-standby-and-wake). No Seed physical pin number is an MCU package pad number.

## Seed header reservations

| Function | Physical Seed pins | Signals |
| --- | --- | --- |
| Headphone enable | 8 | D7 PG10 GPIO; 100 kΩ PAM8908 EN pull-down |
| Panel UART | 14 TX / 15 RX | D13 PB6 / D14 PB7, USART1; crossed to G0 PA3 RX / PA2 TX |
| MIDI | 32 TX / 31 RX | D25 PA0 / D24 PA1, UART4 |
| Header USB unused | 36 D− / 37 D+ | NC; onboard micro-USB selected |
| Audio input | 16 L / 17 R | Mono uses L; unused R grounded at header |
| Audio output | 18 L / 19 R | Line outputs, not headphone drive |
| Ground | 20 / 40 | AGND / DGND; connect as module documentation requires |
| Supply | 39 VIN; 38/21 outputs | VIN NC: protected power enters micro-USB; do not externally drive 3.3 V output pins |

Rev5 codec control uses internal I²C2 PH4/PB11. D24/D25 reservation consumes part of exposed SAI2, so a future external digital audio device needs a new allocation review.

## G0B1 allocation

| Function | Allocation |
| --- | --- |
| Matrix rows 1–5 | PC0, PC3, PC4, PC5, PC9 |
| Matrix columns 1–9 | PD0–PD6, PD8, PD9 |
| Encoder A/B pairs 1–9 | PC1/PC2; PA5/PA6; PA7/PA9; PA10/PA11; PA12/PA15; PB0/PB1; PB2/PB3; PB4/PB5; PC6/PC7 |
| Encoder 9 push | PC8 |
| OLED I²C1 SCL/SDA | PB6/PB7, AF6; 3V3_PANEL pull-ups |
| CC-controller I²C2 SCL/SDA | PB10/PB11, AF6; 3V3_PANEL pull-ups |
| Seed-link USART2 TX/RX | PA2/PA3, AF1, initial 230,400 baud |
| LED timer output | PA8, TIM1_CH1 AF2 |
| Pot / PWR_IN / Seed-3.3 V ADC | PA0 IN0 / PA1 IN1 / PA4 IN4 |
| CC interrupt / eFuse fault | PF1 EXTI1 / PF0 EXTI0 |
| Source-status red LED | PB13 → 1 kΩ → LED anode; cathode GND |
| Main power enable | PB12 → 1 kΩ → eFuse EN; 100 kΩ EN pull-down |
| Recovery | PA13 SWDIO, PA14 SWCLK/BOOT0, PF2 NRST |
| PCB status outputs | PB14 pad 34 PANEL_RUN; PB15 pad 35 SEED_LINK; active high; [circuits](leds.md#internal-pcb-status-indicators--14-november-2026) |
| Unallocated GPIOs | PC11, PC12, PC14, PC15, PB8, PB9 |

Recheck the exact package/alternate functions, reset/boot options, timer/DMA use and all power-off states before entry. PA9–PA12 remap and unused UCPD behavior need explicit configuration. Preserve SWD recovery.

Seed audio/clock/memory initialization should use revision-aware libDaisy. Do not add a carrier oscillator or configure independent memory timings merely because the retired board did. Measure the selected audio rate, UART/MIDI timing, LED timing and full workload on hardware.
