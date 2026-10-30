> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../../hardware.md) and [current task board](../../../../../TASKS.md).

# Power, distribution, and shutdown

> **Architecture review — 26 October 2026:** the working direction is now an MCU-based instrument; see [MCU architecture review](../../../discrete-stm32/docs/hardware/mcu-direction.md). The Pi/Pico-specific wiring, selected boards and power/shutdown proposals below describe the previous prototype and require replacement before an MCU PCB is built. Physical panel and audio requirements remain unless explicitly revised.

[Hardware overview](../../../../../hardware.md)

This is the current Pi 4 / Pico 2 power plan. The wiring below can be drawn now; the main high-side switch and protection still need a complete circuit before PCB manufacture.

## Supply and modules

Use a USB-C PD supply or finished power bank explicitly supporting **15 V / 3 A**, a PD sink breakout configured for 15 V, and a **15 V → regulated 5 V buck module**. The PD board negotiates voltage; it does not replace the buck. Never connect 15 V to the Pi, Pico, LEDs or display.

The conservative output capacity target is **5 V / 6 A**: 3 A allocated to Pi, 2 A to LEDs and 1 A to controls/headroom. These are allocations, not measured consumption. Verify the negotiated PD contract before enabling the full load; some sources fall back to 5 V, which is insufficient input for the proposed buck.

**Existing module: LM2596 HW-411.** Reuse it for a control-board prototype (Pico, display, expander and ADC), initially leaving the Pi and LED power disconnected. The [LM2596 IC is rated for 3 A](https://www.ti.com/lit/ds/symlink/lm2596.pdf); a small anonymous module may sustain less depending on its diode, inductor, capacitors and cooling. It cannot meet the whole-system 6 A target. Set its output to 5.0 V with a meter before connecting electronics, then check voltage and temperature under the actual control load.

**Affordable whole-system candidate:** a larger **XL4016 buck module with heatsinks**, often listed as “XL4016 8A DC DC step down”. No premium Pololu regulator is required. The [XL4016 datasheet](https://www.xlsemi.com/datasheet/XL4016-EN.pdf) supports converting 15 V to 5 V, but its IC rating does not certify an AliExpress module's continuous output. Select an actual board and demonstrate 5 V / 6 A operation, acceptable ripple, startup and enclosed temperature before approving it. At 30 W output even 90% efficiency means about 3.3 W of converter heat. Do not buy solely on an advertised peak-current figure. Measure the instrument: a lower final capacity may be sufficient, but is not established yet.

## What goes where

| Location | Parts |
| --- | --- |
| Off the main PCB, secured in enclosure | USB-C PD breakout; buck module; short wires directly between them |
| Main control PCB | 5 V input connector, protection, standby/switched distribution, high-side switch circuit, Pico, control ICs, LED decoupling and power connectors |
| Raspberry Pi | Pi and later Waveshare audio board, supplied from the switched 5 V branch |
| Separate audio I/O PCB | Current passive jack/distribution circuit; no separate 15 V or analogue regulator required |

The main PCB therefore needs **one incoming 5 V/GND pair**. There is no need to bring 15 V onto it and back out again merely to reach the buck.

```text
USB-C PD source → PD sink (15 V) → buck (5.0 V)
                                      |
                              J_POWER_IN + protection
                                      |
                                  +5V_STBY
                          ____________|____________
                         |                         |
                    SS14 diode              high-side switch
                  bar toward VSYS            (design pending)
                         |                         |
                   Pico VSYS                  +5V_MAIN
                         |                  /      |       \
                 onboard 3.3 V            Pi      LEDs    AHCT buffer
                         |
                    +3V3_CTRL
                  /      |       \
                OLED    MCP     ADS + pull-ups + volume pot

All grounds join the same GND network.
```

The rocker is a low-current request input to the controls, not inserted into this high-current feed. Never switch the common ground.

## Pico 2 and display: exact connections

| Pico physical pin | Connection |
| --- | --- |
| 39 VSYS | +5V_STBY through an **SS14 Schottky diode**, anode to +5V_STBY, cathode/bar to VSYS |
| 36 3V3 OUT | Name this net **+3V3_CTRL**; supply OLED VCC, MCP23017 VDD, ADS1115 VDD, I²C pull-ups and master pot from it |
| 37 3V3_EN | Leave unconnected; pulling it low disables the Pico's regulator and supervisor MCU |
| 40 VBUS | Leave unconnected on the custom PCB; it already connects to the Pico's USB supply |
| GND pins, including 38 | Common GND plane |
| 33 AGND | Common GND, with quiet routing around analogue measurement |
| 35 ADC_VREF | Leave unconnected externally; not a general supply output |

The Pico already makes 3.3 V; **no additional 3.3 V regulator is needed** if the peripheral load fits its budget. Raspberry Pi recommends keeping external 3.3 V loads below 300 mA; check the display's actual consumption. VSYS accepts 1.8–5.5 V. The external diode follows the official external/USB supply arrangement: it prevents USB programming power feeding back into +5V_STBY. A through-hole 1N5819 is an alternative for this low-current control branch. See [Pico 2 power documentation](https://datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf).

Display **VCC means its supply input**, not automatically 5 V. This selected four-pin SSD1309 module is specified for 3.3 V: connect VCC to +3V3_CTRL and GND to GND. SDA/SCL remain on the shared 3.3 V I²C bus.

Pico USB can still power the Pico and 3.3 V controls when the main source is absent. The diode does not isolate UART or other signal pins: unpowered Pi/LED signal backfeed still needs review.

## Capacitors to put in the schematic

All listed capacitors connect **across supply and GND**, not in series. Electrolytic positive goes to supply, negative to GND. These are prototype starting values; final converter stability and total startup inrush must be checked with the selected module.

| Location | Value and placement |
| --- | --- |
| +5V_STBY input after protection | **100 µF / 10 V electrolytic + 100 nF ceramic**, beside J_POWER_IN/protection |
| Pico VSYS after SS14 | **10 µF / 10 V + 100 nF ceramic**, close to the VSYS/GND connection |
| OLED connector, +3V3_CTRL | **10 µF / 10 V + 100 nF ceramic**, beside the connector |
| MCP23017 VDD | **100 nF ceramic** directly beside VDD/GND |
| ADS1115 VDD | **100 nF + 1 µF ceramic** beside VDD/GND, as in the audio/volume schematic |
| +5V_MAIN entry to LED area | **470 µF / 10 V electrolytic**, close to the first LED power branch |
| Each of 28 LEDs | **100 nF ceramic** beside its VDD/GND pads |
| AHCT buffer | **100 nF ceramic** beside its VCC/GND pads |

Use X7R ceramics, rated at least 10 V for this list. Keep local bypass traces short. If a listed capacitor is already drawn, retain it rather than adding a duplicate. The buck module already needs its own input/output capacitors: retain those. No 15 V capacitor is required on a PCB that does not carry 15 V. Any additional capacitor on the 15 V wiring needs at least a 25 V rating and a reason based on the actual module/wiring. Extra capacitance cannot compensate for an undersized converter.

## Connectors and PCB layout

- **J_POWER_IN:** 2 pins, pin 1 +5V_STBY input (before PCB protection), pin 2 GND. Use a two-position screw terminal with a verified **at least 8 A** rating, or directly solder short 18 AWG wires into suitably sized plated holes with strain relief. Keep the net before protection distinct from protected +5V_STBY when drawing it, for example +5V_IN.
- **J_PI_POWER:** 2 current-rated contacts, pin 1 +5V_MAIN, pin 2 GND. For initial Pi-only testing, a short USB-C power lead is convenient. Final header power feeding needs custom protection and a reviewed harness; do not feed a signal GPIO or the Pi's 3.3 V pins. Future COMPUTER USB VBUS must not be tied to the instrument supply.
- **J_ROCKER:** 2 low-current contacts for switch request/GND, using the eventual ADS1115 AIN1 input circuit. A 2.54 mm signal header is fine here; the input needs a defined pull-up and OFF/ON interpretation.

Do not use an ordinary Dupont header or a single JST-XH pair for the entire 6 A feed. Connector clones vary; match the purchased part's pitch, hole dimensions and continuous-current rating. Screw-terminal pitches may be 5.0 or 5.08 mm. For direct-wire pads, a 1.5 mm finished hole and 3 mm pad are a possible starting point for 18 AWG, subject to actual wire fit and fabrication rules.

Use short, broad power pours sized for actual copper weight, current and temperature rise. Avoid routing Pi/LED current through the Pico headers or a narrow ground neck. Maintain a continuous common ground plane; arrange Pi and LED supply/return branches at the distribution area so their large currents avoid the audio and pot/ADC region. Keep the buck and its wiring away from analogue audio traces. Provide test points for GND, +5V_STBY, +5V_MAIN and +3V3_CTRL.

Input fuse/protection values and the main switch are **not yet finalized**. Coordinate them with actual wire, connectors, copper, buck fault behavior and startup current; an arbitrary fuse value is not a completed protection design.

## What OFF means

While external power is attached, +5V_STBY and the Pico/control supply remain live. The Pico blanks the display. +5V_MAIN switches off the Pi, audio board, LEDs and AHCT buffer after Linux has safely halted. Hold LED data low and address signal backfeed into unpowered devices in the final circuit.

1. Rocker ON: Pico requests the high-side stage ON; Pi boots.
2. Rocker OFF: Pico requests Linux shutdown over the existing UART; main power stays on.
3. A configured Pi GPIO signals the final kernel power-off stage through the conditioned ADS1115 AIN2 input.
4. Only then does the Pico disable main power through MCP23017 GPA7 and the switch driver.

An application acknowledgment or fixed delay is not sufficient. See [Raspberry Pi gpio-poweroff](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/README). If Linux hangs, retain power unless a deliberate forced shutdown is implemented. The switch must default OFF during controller reset, support the load/inrush and address reverse current; the exact MOSFET/driver circuit remains the next design task, not a finished schematic.

Unplugging the source removes everything immediately; there is no UPS. Battery provision remains an ordinary finished PD bank plugged into the normal inlet. Check that it sustains the low standby load without automatically shutting off. The separate COMPUTER USB port needs VBUS isolation before connection alongside this supply.

## First bench checks

1. Set the HW-411 to 5.0 V with no electronics attached, then test the control-only branch; verify 3.3 V and peripheral current.
2. Select/test the whole-system converter with a load before connecting the Pi and all LEDs. Check startup overshoot, rail voltage at the Pi, ripple and temperature.
3. Complete the protection/high-side switch and signal-isolation schematic; test cold start, shutdown, rapid rocker changes and attached USB before PCB manufacture.
