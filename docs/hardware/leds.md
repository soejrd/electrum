# RGB LEDs and light guides

[Hardware overview](../../hardware.md)

**Selected: 26× OPSCO SK6805-EC20 addressable RGB LEDs, C2890036**, replacing WS2812B-2020-V6 on 26 November 2026. The panel was reduced from 28 to 26 RGB LED positions on 31 October 2026; the schematic chain has 26 LEDs (LED1–LED26). Firmware channel counts follow the 26-position panel. Use SMD PCB assembly; the light guides still need testing.

## Selected package

**SK6805-EC20** is a top-emitting 2×2×0.65 mm RGB LED with its own controller: **C2890036** at [JLCPCB](https://jlcpcb.com/partdetail/SK6805-EC20/C2890036) and [LCSC](https://www.lcsc.com/product-detail/C2890036.html). Use the [OPSCO SK6805-EC20-001 Rev A1 datasheet supplied for C2890036](https://datasheet.lcsc.com/datasheet/pdf/07c49d22a06f35d4be5cf08c9e5213a0.pdf?productCode=C2890036), dated 25 August 2025; older EC20 sheets use different pin numbers. Each LED controls its own three color channels.

Check the exact LED’s eligibility and stock in the intended JLCPCB assembly service before ordering; do not infer assembly availability from its LCSC listing. Reserve light-guide and rework clearance.

Use exact part numbers when buying. WS2812/SK6812 family names cover different footprints, currents, timing, and mounting directions. Listings establish sourcing candidates, not guaranteed future stock. On AliExpress, search the exact part number and check the supplied datasheet and samples before treating parts as interchangeable.

## Control and wiring

```text
G0B1 PA8 / TIM1_CH1 → 5 V logic buffer → 330 Ω resistor → LED 1 DIN (pin 2)
LED 1 DOUT → LED 2 DIN → … → LED 26 DIN
5 V and GND → every LED in parallel; common ground with MCU
```

- Fit the 5 V **SN74AHCT1G125** buffer and input pull-down from the circuit table below; retain the existing 5 V data drive.
- Start with a 330 Ω series data resistor near the buffer output; confirm signal quality on the actual PCB. Keep the first data connection short. This is a signal-damping resistor, not an LED current-setting resistor.
- Distribute LED power through suitably sized copper, with board-level bypass and bulk capacitance near the LED supply entry. Do not power the LEDs from an MCU GPIO or its 3.3 V regulator.
- Drive the chain from G0B1 using a timer/DMA waveform so transmission does not block input scanning. Verify the chosen timer channel, DMA request and GPIO together; no RP2350 PIO dependency remains.

The selected OPSCO datasheet specifies 24-bit GRB data, nominal 800 kbit/s, a reset low interval of at least 200 µs, and a minimum input-high level of 0.6×VDD (3.0 V at 5 V). Its nominal data pulses are T0H/T0L = 0.30/0.90 µs and T1H/T1L = 0.90/0.30 µs. Configure and qualify the timer waveform against this sheet; the earlier WS2812 timing is not the new part's specification. At 800 kbit/s, 26 pixels take about 0.78 ms plus reset. Retain **100 nF from VDD to GND beside each LED**. Use the exact selected package's pin numbering.

### MCU and buffer pins

The assigned G0B1 LED output goes to buffer **A, pin 2**. Keep the 100 kΩ pull-down from that input to GND. Buffer **Y, pin 4** goes through 330 Ω to LED1 **DIN, pin 2**. Buffer **/OE, pin 1**, and **GND, pin 3**, go to GND; **VCC, pin 5**, goes to 5V_MAIN. Fit the buffer's 100 nF bypass between VCC/GND. See the [TI SOT-23-5 datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf).

Every LED has **VDD pin 3 to 5V_MAIN** and **GND pin 1 to common ground**, with its own 100 nF bypass capacitor. Chain **DOUT pin 4 to the next LED DIN pin 2**; leave LED26 DOUT unused. Only one buffer and first-data series resistor are required for this chain. Firmware can map physical chain order to panel positions; the chain does not need to follow musical numbering.

## Power and brightness

The selected sheet gives typical 5 mA per color and 0.5 mA quiescent current per pixel. An **estimate** for 26 full-white LEDs is `26 × (3 × 5 + 0.5) mA ≈ 403 mA`, about 2.0 W at 5 V, before buffer current. This is not a guaranteed maximum or a measurement. Retain the existing **1,120 mA LED/buffer allocation** in [power.md](power.md); the replacement does not reduce the specified power-path capacity or overall 2,100 mA budget. Confirm fitted-part current and rail behavior during bring-up.

Panel indicators will probably need only a fraction of maximum brightness. Add a global brightness limit and perceptual/gamma correction in firmware, then tune by eye through the finished panel. Size the power path for the chosen hardware's credible worst case even if normal operation is dimmer. Keep pulsed LED supply currents away from sensitive audio paths and test for audible interference.

## LED branch: committed starting circuit

| Quantity | Component | Connection |
| --- | --- | --- |
| 26 | OPSCO SK6805-EC20, C2890036 | Pin 3 VDD to 5V_MAIN; pin 1 GND to common ground |
| 26 | 100 nF ceramic, X7R, ≥10 V, 0603 imperial | One across each LED's VDD/GND, close to the pads |
| 1 | 470 µF electrolytic, 10 V | Across 5 V/GND near the LED power distribution; positive to 5 V |
| 1 | TI SN74AHCT1G125DBVR, **C7484**, SOT-23-5 | VCC to 5 V, GND and active-low OE to GND |
| 1 | 100 nF ceramic, ≥10 V | Beside buffer VCC/GND |
| 1 | 330 Ω resistor, 0603 imperial | Buffer Y output to first LED DI |
| 1 | 100 kΩ resistor, 0603 imperial | Buffer A input to GND; MCU GPIO also connects to A |

Use TI C7484 for this LED buffer. The MIDI OUT driver is reviewed separately; see [I/O](io.md#trs-midi-circuit). Fit the buffer in the starting PCB, rather than leaving this as an optional choice. It drives the chain at 5 V and its input pull-down holds data low during MCU startup. Use the [TI datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf) for the chosen package's pin numbers. There are no external current-setting resistors per RGB channel.

The 470 µF is a definite prototype value, not a claim that every supply/layout requires exactly that capacitance. Check adapter startup/inrush compatibility and measure rail dips during bring-up. Its 10 V rating is a maximum working-voltage rating, not the intended supply voltage. The 100 nF capacitors handle local switching; the bulk capacitor cannot replace them.

## Printed light guides

SMD LEDs beneath custom guides are a sensible direction, but **prototype the optics before routing all 26 positions**. Treat printed transparent parts as an experiment: layer lines and material haze can make them behave more like diffusers than efficient light pipes.

- Start with a short, straight guide over each top-emitting LED and a frosted or translucent viewing face.
- Try clear and translucent material, several guide heights, and different LED-to-guide gaps. The RGB dies need enough space/diffusion to mix into one apparent color.
- Add opaque separators or a black carrier between indicators to prevent light bleeding into neighboring guides.
- Compare against a bought molded light pipe or a translucent cap over a small mixing cavity. This gives a reference if printed guides look uneven or too dim.
- Test red, green, blue, white, and dim mixed colors from several viewing angles under room light and in the dark.

See [EasyEDA workflow](../easyeda.md) and the [system power plan](power.md).

## PCB1 release discrepancy — 12 November 2026

The specified common ground is not implemented in the captured Board1 design: LED1–LED26 pin 2 share `$1N159`, containing only those LED pins, while their bypass capacitors use `GND`. Task 6 confirmed this in schematic and live PCB reads. This is a release blocker; no correction was authorized/applied. The 0.254 mm LED-return network also needs a current-path review. See [task-6 findings](tasks/pcb/06-check-release.md#further-checks-and-release-blockers--12-november-2026). The former C52917434 listing stated Standard Only PCBA; this historical restriction does not determine C2890036 eligibility, and final service/stock checks remain required.

Follow-up 12 November: owner corrected the LED ground/return. Fresh schematic/PCB comparison confirms all 26 LED ground pins on GND, 743 netted pads across 165 nets with no mismatches; native PCB DRC clean. The isolated-ground finding above is resolved on the current revision.


## Internal PCB status indicators — 14 November 2026

Owner-approved circuit additions: four discrete service LEDs on the carrier, separate from the 26 panel RGB positions and existing POWER_RED indicator. These are documented connections, not yet entered or checked in CAD; firmware and bench behavior remain unvalidated. Keep the fixed panel unchanged. CAD reference designators and exact LED catalogue parts are assigned during schematic entry; do not treat the identifiers below as existing CAD designators.

| Circuit identifier / PCB label | LED selection | Source / MCU package pad | Series resistor | Exact connection |
| --- | --- | --- | --- | --- |
| STATUS_PANEL_PWR / `3V3 PANEL` | Low-current yellow-green, nominal Vf 2.1 V | 3V3_PANEL; no GPIO | 1.5 kΩ | 3V3_PANEL → resistor → LED anode A; cathode K → GND |
| STATUS_MAIN_PWR / `5V MAIN` | Low-current yellow-green, nominal Vf 2.1 V | 5V_MAIN; no GPIO | 3.3 kΩ | 5V_MAIN → resistor → LED anode A; cathode K → GND |
| PANEL_RUN / `PANEL RUN` | Low-current amber, nominal Vf 2.0 V | U3 STM32G0B1RCT6 PB14, LQFP64 pad 34 | 1.5 kΩ | PB14 → resistor → LED anode A; cathode K → GND |
| SEED_LINK / `SEED LINK` | Low-current amber, nominal Vf 2.0 V | U3 STM32G0B1RCT6 PB15, LQFP64 pad 35 | 1.5 kΩ | PB15 → resistor → LED anode A; cathode K → GND |

Use one resistor per LED, 0603 imperial, 1%, ≥0.1 W. Select discrete 0603 LEDs specified for visibility at approximately 1 mA; yellow-green here means a low-forward-voltage part, not a roughly 3 V true-green LED. Confirm the selected LED's A/K footprint mapping from its datasheet; numeric LED pad polarity is part-specific. No transistor, external driver or connection to Seed GPIO is needed. Never connect 5V_MAIN to either status GPIO.

Nominal currents from I = (Vsource − Vf) / R: 0.80 mA for 3V3 PANEL, 0.88 mA for 5V MAIN, and approximately 0.87 mA per amber LED at 3.3 V GPIO high (actual GPIO drop and LED Vf change the result). Worst resistor dissipation even with an LED short is below 10 mW at 3.6 V / 1.5 kΩ or 5.5 V / 3.3 kΩ. Brightness is a bring-up check, not a measured result.

Configure PB14/PB15 as low-speed push-pull GPIO outputs, no pull-up/down, active high. Preload both output latches low before enabling output mode; keep both off through initial power admission. Reset leaves no driven LED current; no external pull-down is required for this indicator-only load. Keep alternate peripheral outputs disabled on these pins.

- PANEL RUN: toggle every 500 ms after panel initialization (1 Hz full cycle), from the main service loop after it has serviced its normal work. Do not generate a free-running timer/interrupt blink that continues while that loop is stuck. A frozen LED is not a heartbeat.
  Owner's choice for now (14 December 2026): steady at a tenth brightness, from TIM15 on PB14, in the diagnosis firmware. It therefore shows that the panel chip started, not that its loop still runs.
- SEED LINK: illuminate after a valid, version-compatible Seed heartbeat arrives over the existing UART. Specify a 250 ms heartbeat interval; turn off on 1 s without a valid heartbeat, main-power disable, link reset or protocol mismatch. This requires the heartbeat protocol/firmware to be implemented. It proves recent Seed communication, not audio correctness or absence of underruns.
- The rail indicators work without firmware. They show voltage presence, not a calibrated power-good threshold. 3V3 PANEL can be on while main power is refused; 5V MAIN must be off in that state. They do not connect the two 3.3 V domains.

Allocation checks: PB14/PB15 were unallocated in the pin plan and have empty signal names on U3 pads 34/35 in the saved [12 November schematic readback](tasks/pcb/evidence/06_Schematic1_after_owner_fixes.json). Package pads and GPIO capability checked against ST [DS13560 Rev 6](https://www.st.com/resource/en/datasheet/stm32g0b1rc.pdf), LQFP64 pinout and GPIO/Port B tables. This is an offline allocation check, not a fresh live-CAD/ERC check. Reconfirm the pins are still unused when entering the additions, then update CAD BOM/netlist and assembly exports. Check polarity, rail-only operation, heartbeat stall/timeout behavior and brightness on the assembled board.
