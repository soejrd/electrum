> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../hardware.md) and [current task board](../../../../TASKS.md).

# EasyEDA schematic and PCB workflow

> **26 October 2026 target review:** [MCU architecture review](../../discrete-stm32/docs/hardware/mcu-direction.md) proposes soldered audio/panel MCUs. Pi/Pico/module-specific instructions below describe the previous prototype; do not use them as the new MCU schematic or footprint/pin allocation.

[Hardware overview](../../../../hardware.md)

Component wiring lives in the relevant [hardware notes](../../../../hardware.md#documentation). This guide covers library placement, schematic capture, layout, and bring-up.

## Assembly baseline — 26 October 2026

Use **SMD PCB assembly**, as requested by the owner. Select exact assembly-library parts and record manufacturer order code, C-number, package, footprint and current service stock. LCSC retail stock alone does not confirm JLCPCB assembly stock. The panel MCU is **STM32G0B1RCT6, C3034735**, listed as SMT Assembly for Economic and Standard service; see the [dated sourcing check](../../discrete-stm32/docs/hardware/mcu-direction.md#assembly-and-sourcing-refinement--26-october-2026). Review the complete BOM and placement file against the actual assembly quote before manufacture. No assembly order or parts purchase has been placed.

The Pi/Pico and hand-assembly preferences retained in historical sections below are superseded by this assembly baseline and the MCU decision.

## Start the outline before finishing the schematic

Mechanical planning and component placement can start now. Convert the partial schematic once so it and the PCB stay associated, then update that same PCB as the schematic evolves. Do not create disconnected copies of electrical footprints just to arrange them.

1. Check that the parts you want to place have assigned footprints. Unfinished electrical connections may remain while exploring layout; resolve schematic/DRC errors before manufacture.
2. **Standard:** use Design → Convert to PCB. In the PCB editor, set **Board OutLine** as the active layer and draw a closed perimeter with Track/Arc, or use Tools → Set Board Outline where available. See the [Standard outline guide](https://docs.easyeda.com/en/PCB/Board-Outline/).
3. **Pro:** keep the schematic and PCB under the same board and use Design → Schematic to PCB. In the PCB editor, use **Place → Board Outline → Rectangle** (or polygon). See the [Pro outline guide](https://prodocs.easyeda.com/en/pcb/place-board-outline/) and [schematic update guide](https://prodocs.easyeda.com/en/schematic/design-update-convert-schematic-to-pcb/).
4. Work in millimetres and set exact dimensions/coordinates in Properties. The outline must be one closed, non-overlapping perimeter; a silkscreen rectangle does not define the manufactured board edge. Remove any unwanted automatically generated outline.
5. Place mounting holes, switches, encoders, LEDs, display, panel jacks, and power/data connectors according to the enclosure. Then fit the Pico, expander, power parts, and other supporting circuitry. Leave space for the Pi/audio-board stack, plugs, cable bends, sockets, caps, nuts, and assembly tools.
6. Use consistent X/Y coordinates and a practical placement grid for control spacing. Keep artwork showing the front panel or component envelopes on a documentation/mechanical layer; panel cutouts are not automatically PCB cutouts.
7. Print the layout at 1:1 and compare physical caps, knobs, display, and connectors. Check both sides of the board and the 3D stack before fixing dimensions. Save a snapshot before major updates and lock mechanically fixed parts once their positions are verified.
8. When the schematic changes, use **Update PCB / Import Changes** on the existing design. Review the change list. Existing components should retain placement; changed/deleted devices or footprints require attention. Do not delete and recreate unchanged schematic parts unnecessarily, because their identities associate them with the PCB.

You can place the controls and adjust the outline before routing. Keep the electrical schematic as the source of connectivity and finish verification before ordering.

## Physical Pi connection

Reserve a keyed three-pin UART connector at a convenient edge of the custom PCB. Route it to Pico GP0/TX, GP1/RX, and GND; a short harness connects to the Pi GPIO header through an accessible stacking header or breakout alongside the DA7212 board. See the [exact connector pinout](hardware/controller.md#physical-uart-cable). Power is separate from this three-wire connector.

## Wire pads and cheap connectors in EasyEDA Pro

You can solder wires directly into ordinary **plated through-hole pads**. A connector footprint does not require a connector to be fitted.

### Simplest: a pin-header footprint used as wire pads

1. In the schematic, open the device library (`Shift+F`) and search terms such as `PinHeader 1x02 2.54`, `Header 1x03 2.54`, or `PinHeader 1x06 2.54`. Library names vary; select a real device with the correct number of pins and an assigned through-hole footprint.
2. Name it for its job, e.g. J_AUDIO_OUT, and wire each pin/net in the schematic. Mark its value/BOM note `WIRE PADS — DO NOT FIT HEADER` if it is for direct soldering.
3. Check that symbol pin 1 maps to footprint pad 1, etc., then update the appropriate PCB from its schematic. Solder the wires into the holes instead of populating a header.
4. Check the hole against the actual stripped/tinned wire. For small internal signal wires, **1.0 mm drill / 2.0 mm pad / 2.54 mm pitch** is a practical custom-footprint starting point, not a requirement or an assertion that every library header uses those dimensions. Change the footprint or clone/edit it if larger pads are needed. Keep adequate copper annulus and clearances.
5. Add pin-1 and signal labels and a nearby mechanical cable-tie/strain-relief provision. A solder joint should not carry cable tugging loads.

For a custom wire-pad footprint, create numbered multi-layer plated pads in the footprint editor and assign that footprint to the schematic connector device. Pro also supports **Place → Pad** directly on a PCB: set the correct layer/type, plated hole, dimensions and net in Properties. Standalone pads are useful for one-off work, but a schematic-backed device preserves the pin/net mapping when updating the board. Use a plated pad, not an unplated mounting hole; a hole by itself is not an electrical connection.

References: [Pro device/library placement](https://prodocs.easyeda.com/en/schematic/side-panel-bottom-library/), [Pro pad tool](https://prodocs.easyeda.com/en/pcb/place-pad/), [pad layer/dimension settings](https://prodocs.easyeda.com/en/footprint/pad-layer-size/).

### Removable cables

| Option | Good use | Notes |
| --- | --- | --- |
| Direct-solder pads | Cheapest, low-height prototype wiring | No connector purchase; add strain relief; removal requires desoldering |
| XH-style wire-to-board | Default for short removable 2/3/6-wire internal harnesses | Buy matching PCB headers plus **precrimped/prewired leads** to avoid needing a crimp tool |
| 2.54 mm pin header + female housing | Breadboard/bench prototype | Simple, but unshrouded individual contacts are easier to reverse or loosen |
| Shrouded 2.54 mm IDC ribbon, e.g. 2×3 or 2×5 | Several low-current digital/control connections between boards | Keyed orientation; verify cable numbering end-to-end; consider ground positions |

For AliExpress, search `XH 2.5mm 2P 3P 6P prewired cable PCB header kit`, or `IDC 2.54mm 2x3 6 pin ribbon cable boxed header`. These are search terms, not a verified seller/part recommendation. Many XH-style listings incorrectly call the pitch 2.54 mm; **genuine JST XH is 2.50 mm**. Match the purchased header/cable drawing and sample to the footprint. See [JST XH specifications](https://www.jst-mfg.com/product/index.php?lang=2&series=277).

For this instrument, use a separate **three-wire L/R/GND audio harness** from the Pi/audio board to the audio I/O PCB, and a separate input signal/ground harness to the codec AUX input later. Keep them short; use shielded audio cable where runs/coupling justify it. IDC is optional, not required for audio. Keep LED/multi-amp supply currents out of the audio signal ground wire and do not assume these signal connectors can carry the whole system's power budget. Genuine XH's current rating depends on wire/contact conditions; inexpensive compatible kits need their own verification.

## MCU, expander, and display

Search for the **complete Raspberry Pi Pico 2 module**, not a bare RP2040/RP2350 IC. A verified original Pico module footprint can also be used if its pin numbering and mechanical dimensions match the Pico 2; label the BOM as Pico 2. Verify its symbol against the official 40-pin module pinout, its two header rows, board outline, and USB access. For a socketed module, use mating 2.54 mm female headers on the custom PCB and male pins on the Pico. A Pico-compatible clone must match the chosen board's mechanical dimensions and pinout; a generic RP2040 board is not automatically interchangeable.

For the expander, search **C47023** and verify the manufacturer part number and SOIC-28 footprint. The display should be represented by the connector/module actually being purchased, including its pin order and mounting holes. Use a four-pin connector for the confirmed I²C display, and verify its mechanical dimensions and physical pin order from the actual module before routing.

## Audio schematic and PCB placement

Use the [audio hardware document](../../../hardware/audio.md) for the selected AIC3204 codec, sockets, master-volume control, mute and remaining circuit work. Follow its [placement order](../../../hardware/audio.md#easyeda-placement-order): codec, analogue components and jacks share the separate audio I/O PCB; the volume pot stays on the control board.

## LED schematic and layout

These steps describe the schematic and PCB to draw; no EasyEDA project has been generated. The starting circuit uses a regulated **5 V LED rail**, a **5 V-powered AHCT buffer**, and **3.3 V MCU data** at the buffer input. The LED data pin is GP27 (physical Pico pin 32); see the [GPIO allocation](hardware/controller.md#gpio-allocation).

### 1. Place the exact component

Open the component library and search **C52917434**, then confirm the manufacturer part number is **WS2812B-2020-V6**. Place the complete device with its assigned footprint, rather than a generic RGB LED symbol. In Standard, the library opens with **Shift+F**; Pro also supports the device placement dialog with **Shift+F**. See the official [Standard library guide](https://docs.easyeda.com/en/Schematic/Libraries/) or [Pro device library guide](https://prodocs.easyeda.com/en/schematic/side-panel-bottom-library/).

Check the symbol-to-pad mapping against the V6 datasheet:

| Pin/pad | Function | Connection |
| --- | --- | --- |
| 1 | DO | Next LED's DI |
| 2 | GND | Ground plane |
| 3 | DI | Previous LED's DO; first LED receives buffer output through R1 |
| 4 | VDD | `+5V_LED` |

Use the datasheet's package drawing to check orientation and pad dimensions in the library preview. Pin numbers, not the symbol's left/right arrangement, determine connectivity. Do not substitute another four-pad WS2812 footprint on appearance alone.

### 2. Draw one pixel, then repeat

Place one LED and one **100 nF ceramic capacitor**, using a convenient **0603 imperial / 1608 metric** capacitor footprint. A 10 V or higher X7R capacitor is a suitable starting choice. Connect the capacitor between the LED's VDD and GND; it is not in series with either pin.

```text
                         +5V_LED
                            |
                       +----+----+
                       |         |
                    pin 4       100 nF
BUFFER Y------330Ω--pin 3  LED1   |
                    pin 2       |
                       |         |
                       +----+----+
                            |
                           GND

LED1 pin 1 (DO) ───────── LED2 pin 3 (DI)
```

Copy this LED/capacitor pair until there are 28, keeping reference designators unique. Connect **all VDD pins to the same `+5V_LED` net** and **all GND pins to GND**. Only data is daisy-chained: LED1 DO → LED2 DI, continuing through LED28. Leave LED28 DO unconnected and mark it intentionally unused if the schematic checker requires it. Do not join all DI pins together.

Use separate inter-pixel net names such as `LED_01_TO_02` and `LED_02_TO_03` if wires would clutter the drawing. Identical net labels electrically join points, so do not reuse one data label across the whole chain. R1 goes between the buffer output and first pixel; each RGB channel already has internal current control, so there are no three external color resistors per LED.

The MCU, buffer, and LEDs are on this same PCB: connect them with traces, without an inter-board LED connector. Add a **470 µF, 10 V bulk capacitor** across the LED rail near its distribution point as an initial design value; check the regulator's allowed capacitance and startup behavior. If the Pi and LEDs share a supply, feed each through a suitably rated power path. Keep MCU/buffer and LED power sequencing compatible.

### 3. Transfer to PCB and place for the panel

Check schematic nets and footprint assignments before transferring. Standard uses **Convert to PCB**, then **Update PCB** for later changes; Pro has the corresponding **Update PCB/Convert Schematic to PCB** command. Follow the [Standard transfer guide](https://docs.easyeda.com/en/Schematic/Convert-to-PCB/index.html) or [Pro transfer guide](https://prodocs.easyeda.com/en/schematic/design-update-convert-schematic-to-pcb/index.html).

- Place LEDs at the actual panel/light-guide centers first. Place their capacitors close to VDD/GND with short connections, while retaining soldering and guide clearance.
- Route the chain through neighboring LEDs in a convenient physical order. Record which chain index belongs to which panel position; firmware can map musical order separately.
- Use a continuous ground plane and generous 5 V distribution. Calculate power trace/pour widths from copper thickness, length, current, and acceptable voltage drop; the main feed carries much more current than an individual LED branch. Avoid long, thin power necks between all 28 LEDs.
- A 0.25 mm data trace is a reasonable initial routing choice for a short panel PCB, subject to fabrication rules. Keep it over a continuous ground reference. If the first data connection leaves the PCB or becomes long, check the buffer output and signal integrity.
- Add accessible test pads for `+5V_LED`, GND, first DI, and a few intermediate DO signals. Mark LED1, pin-1 orientation, and chain direction on silkscreen without covering solder pads.
- Rebuild copper fills and run DRC, resolving shorts, clearance errors, and unintended unrouted nets. Inspect pad orientation, solder-mask openings, and the final Gerbers. DRC does not verify that an imported footprint matches the actual LED. See [EasyEDA's DRC guide](https://docs.easyeda.com/en/PCB/Design-Rule-Check/).

### 4. Assemble and bring up

Use SMD PCB assembly for the new design; the earlier bare-PCB/hand-assembly approach is superseded. First make a **3–4 pixel test board** with the same footprint, capacitors, and panel spacing. Check supply polarity and resistance before power-up, then use a current-limited supply and low initial brightness. Send a walking red/green/blue pattern to verify data order and solder joints. Fit the guides and test mixed colors before scaling to all 28. Start dark in firmware and use PIO/DMA for updates once the control firmware is integrated.
