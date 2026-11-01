# RGB LEDs and light guides

[Hardware overview](../../hardware.md)

**Selected: 26× Worldsemi WS2812B-2020-V6 addressable RGB LEDs, C52917434.** The panel was reduced from 28 to 26 RGB LED positions on 31 October 2026; the schematic chain has 26 LEDs (LED1–LED26). Firmware channel counts follow the 26-position panel. The existing 3 mm LEDs are mechanical placeholders. Use SMD PCB assembly; the light guides still need testing.

## Selected package

**WS2812B-2020-V6** is a top-emitting 2×2 mm RGB LED with its own controller: **C52917434** at [JLCPCB](https://jlcpcb.com/partdetail/Worldsemi-LED/C52917434) and [LCSC](https://www.lcsc.com/product-detail/C52917434.html). Worldsemi documents the V6 transition in its [product upgrade notice](https://www.world-semi.com/web/index.php?classid=19&id=587&lanstr=en&topclassid=19). **No separate LED driver IC is needed:** each LED already controls its three color channels.

Check the exact LED’s eligibility and stock in the intended JLCPCB assembly service before ordering; do not infer assembly availability from its LCSC listing. Reserve light-guide and rework clearance.

Use exact part numbers when buying. WS2812/SK6812 family names cover different footprints, currents, timing, and mounting directions. Listings establish sourcing candidates, not guaranteed future stock. On AliExpress, search the exact part number and check the supplied datasheet and samples before treating parts as interchangeable.

## Control and wiring

```text
G0B1 PA8 / TIM1_CH1 → 5 V logic buffer → 330 Ω resistor → LED 1 DI (pin 3)
LED 1 DOUT → LED 2 DIN → … → LED 26 DIN
5 V and GND → every LED in parallel; common ground with MCU
```

- Fit the 5 V **SN74AHCT1G125** buffer and input pull-down from the circuit table below. Direct 3.3 V drive is possible with the exact V6 under suitable output/rail conditions, but the starting design uses the buffer for margin.
- Start with a 330 Ω series data resistor near the buffer output; confirm signal quality on the actual PCB. Keep the first data connection short. This is a signal-damping resistor, not an LED current-setting resistor.
- Distribute LED power through suitably sized copper, with board-level bypass and bulk capacitance near the LED supply entry. Do not power the LEDs from an MCU GPIO or its 3.3 V regulator.
- Drive the chain from G0B1 using a timer/DMA waveform so transmission does not block input scanning. Verify the chosen timer channel, DMA request and GPIO together; no RP2350 PIO dependency remains.

The [WS2812B-2020-V6 datasheet, revision V1.4](https://datasheet.lcsc.com/datasheet/pdf/a29e59ba4bc7e47e236b4d50b6c26345.pdf?productCode=C52917434) specifies 24-bit GRB data, up to 800 kbit/s, a reset low interval of at least 280 µs, and a minimum input-high level of 0.55×VDD (2.75 V at 5 V). For 26 LEDs, transmission takes about 0.78 ms plus reset. Fit **100 nF from VDD to GND beside each LED**, following its current application circuit; older documentation saying capacitors are unnecessary should not override this revision. Use its exact footprint and pin numbering rather than the MINI's.

### MCU and buffer pins

The assigned G0B1 LED output goes to buffer **A, pin 2**. Keep the 100 kΩ pull-down from that input to GND. Buffer **Y, pin 4** goes through 330 Ω to LED1 **DI, pin 3**. Buffer **/OE, pin 1**, and **GND, pin 3**, go to GND; **VCC, pin 5**, goes to 5 V. Fit the buffer's 100 nF bypass between VCC/GND. See the [TI SOT-23-5 datasheet](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf).

Every LED has VDD pin 4 to 5 V and GND pin 2 to common ground, with its own 100 nF bypass capacitor. Chain LED DO pin 1 to the next LED DI pin 3; leave the last DO unused. Only one buffer and first-data series resistor are required for this chain. Firmware can map physical chain order to panel positions; the chain does not need to follow musical numbering.

## Power and brightness

For the V6, 12 mA per color gives an **estimate** of about 0.94 A for 26 full-white LEDs, roughly 4.7 W at 5 V. This is not a guaranteed maximum supply-current specification. The selected power budget reserves **1.20 A for LEDs/buffer**, including allowance above this estimate. Measure the exact parts; full white is not a guaranteed worst-case current specification. The total budget includes Seed input, panel MCU, display, headphone amp and interfaces; do not count Seed’s onboard components a second time. Different WS2812 revisions may consume substantially different currents.

Panel indicators will probably need only a fraction of maximum brightness. Add a global brightness limit and perceptual/gamma correction in firmware, then tune by eye through the finished panel. Size the power path for the chosen hardware's credible worst case even if normal operation is dimmer. Keep pulsed LED supply currents away from sensitive audio paths and test for audible interference.

## LED branch: committed starting circuit

| Quantity | Component | Connection |
| --- | --- | --- |
| 26 | WS2812B-2020-V6, C52917434 | VDD to 5 V, GND to common ground |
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
