# EasyEDA schematic and PCB workflow

[Hardware overview](../hardware.md)

Component wiring lives in the relevant [hardware notes](../hardware.md#documentation). This guide covers library placement, schematic capture, layout, and bring-up.

## Assembly baseline — 26 October 2026

Use **SMD PCB assembly**, as requested by the owner. Select exact assembly-library parts and record manufacturer order code, C-number, package, footprint and current service stock. LCSC retail stock alone does not confirm JLCPCB assembly stock. The panel MCU is **STM32G0B1RCT6, C3034735**, listed as SMT Assembly for Economic and Standard service; see the [dated sourcing check](hardware/mcu-direction.md#assembly-and-sourcing-refinement--26-october-2026). Review the complete BOM and placement file against the actual assembly quote before manufacture. No assembly order or parts purchase has been placed.

Use the current MCU/codec pin maps once validated; no old Pi/Pico pin numbers carry over. [Previous workflow snapshot](archive/pi-prototype/docs/easyeda.md).

## Start the outline before finishing the schematic

Mechanical planning and component placement can start now. Convert the partial schematic once so it and the PCB stay associated, then update that same PCB as the schematic evolves. Do not create disconnected copies of electrical footprints just to arrange them.

1. Check that the parts you want to place have assigned footprints. Unfinished electrical connections may remain while exploring layout; resolve schematic/DRC errors before manufacture.
2. **Standard:** use Design → Convert to PCB. In the PCB editor, set **Board OutLine** as the active layer and draw a closed perimeter with Track/Arc, or use Tools → Set Board Outline where available. See the [Standard outline guide](https://docs.easyeda.com/en/PCB/Board-Outline/).
3. **Pro:** keep the schematic and PCB under the same board and use Design → Schematic to PCB. In the PCB editor, use **Place → Board Outline → Rectangle** (or polygon). See the [Pro outline guide](https://prodocs.easyeda.com/en/pcb/place-board-outline/) and [schematic update guide](https://prodocs.easyeda.com/en/schematic/design-update-convert-schematic-to-pcb/).
4. Work in millimetres and set exact dimensions/coordinates in Properties. The outline must be one closed, non-overlapping perimeter; a silkscreen rectangle does not define the manufactured board edge. Remove any unwanted automatically generated outline.
5. Place mounting holes, switches, encoders, LEDs, display, panel jacks, and power/data connectors according to the enclosure. Then place the panel MCU, main MCU/memory/USB area and power circuits, with the codec and jacks on the separate audio PCB. Leave room for decoupling, clock routing, plugs, cable bends, sockets, caps and nuts.
6. Use consistent X/Y coordinates and a practical placement grid for control spacing. Keep artwork showing the front panel or component envelopes on a documentation/mechanical layer; panel cutouts are not automatically PCB cutouts.
7. Print the layout at 1:1 and compare physical caps, knobs, display, and connectors. Check both sides of the board and the 3D stack before fixing dimensions. Save a snapshot before major updates and lock mechanically fixed parts once their positions are verified.
8. When the schematic changes, use **Update PCB / Import Changes** on the existing design. Review the change list. Existing components should retain placement; changed/deleted devices or footprints require attention. Do not delete and recreate unchanged schematic parts unnecessarily, because their identities associate them with the PCB.

You can place the controls and adjust the outline before routing. Keep the electrical schematic as the source of connectivity and finish verification before ordering.

## Board interconnects

Reserve the H743↔G0B1 UART and the audio PCB’s digital-audio/control/power interconnect. Keep SWD/reset access to both MCUs. Choose keyed connectors and pin order only after the simultaneous peripheral/power plan is complete; preserve signal return paths and prevent backfeeding unpowered boards. See [controller](hardware/controller.md#main-mcu-link) and [audio](hardware/audio.md).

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

The new audio PCB carries its own codec and jacks, so no internal Pi headphone/AUX cables are required. Size any power contacts for the actual load; these signal connector examples do not establish a whole-system current rating.

## MCUs and display

Place the exact **STM32H743IIT6 LQFP176**, **STM32G0B1RCT6 LQFP64 (C3034735)**, **AIC3204 QFN32-EP (C24109)** and **USB3300** devices with verified footprints. Match symbol pins, exposed pads, package orientation, decoupling and debug access to the manufacturer documents. Use the selected [memory parts](hardware/memory.md) and [interface parts](hardware/proposals.md); clock parts, support passives and the simultaneous pin map remain to finalize. Use a verified four-pin connector and mechanical outline for the purchased SSD1309 module; confirm its physical pin order.

## Audio schematic and PCB placement

Use the [audio hardware document](hardware/audio.md) for the selected AIC3204 codec, sockets, master-volume control, mute and remaining circuit work. Follow its [placement order](hardware/audio.md#easyeda-placement-order): codec, analogue components and jacks share the separate audio I/O PCB; the volume pot stays on the control board.

## LED schematic and layout

These steps describe the schematic and PCB to draw; no EasyEDA project has been generated. The starting circuit uses a regulated **5 V LED rail**, a **5 V-powered AHCT buffer**, and **3.3 V MCU data** at the buffer input. The LED data pin must support the selected G0B1 timer/DMA output; see the [GPIO allocation](hardware/controller.md#gpio-allocation).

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

The MCU, buffer, and LEDs are on this same PCB: connect them with traces, without an inter-board LED connector. Add a **470 µF, 10 V bulk capacitor** across the LED rail near its distribution point as an initial design value; check the regulator's allowed capacitance and startup behavior. Feed the LED and MCU/audio branches through separately budgeted power paths. Keep MCU/buffer and LED power sequencing compatible.

### 3. Transfer to PCB and place for the panel

Check schematic nets and footprint assignments before transferring. Standard uses **Convert to PCB**, then **Update PCB** for later changes; Pro has the corresponding **Update PCB/Convert Schematic to PCB** command. Follow the [Standard transfer guide](https://docs.easyeda.com/en/Schematic/Convert-to-PCB/index.html) or [Pro transfer guide](https://prodocs.easyeda.com/en/schematic/design-update-convert-schematic-to-pcb/index.html).

- Place LEDs at the actual panel/light-guide centers first. Place their capacitors close to VDD/GND with short connections, while retaining soldering and guide clearance.
- Route the chain through neighboring LEDs in a convenient physical order. Record which chain index belongs to which panel position; firmware can map musical order separately.
- Use a continuous ground plane and generous 5 V distribution. Calculate power trace/pour widths from copper thickness, length, current, and acceptable voltage drop; the main feed carries much more current than an individual LED branch. Avoid long, thin power necks between all 28 LEDs.
- A 0.25 mm data trace is a reasonable initial routing choice for a short panel PCB, subject to fabrication rules. Keep it over a continuous ground reference. If the first data connection leaves the PCB or becomes long, check the buffer output and signal integrity.
- Add accessible test pads for `+5V_LED`, GND, first DI, and a few intermediate DO signals. Mark LED1, pin-1 orientation, and chain direction on silkscreen without covering solder pads.
- Rebuild copper fills and run DRC, resolving shorts, clearance errors, and unintended unrouted nets. Inspect pad orientation, solder-mask openings, and the final Gerbers. DRC does not verify that an imported footprint matches the actual LED. See [EasyEDA's DRC guide](https://docs.easyeda.com/en/PCB/Design-Rule-Check/).

### 4. Assemble and bring up

Use SMD PCB assembly for the new design; the earlier bare-PCB/hand-assembly approach is superseded. First make a **3–4 pixel test board** with the same footprint, capacitors, and panel spacing. Check supply polarity and resistance before power-up, then use a current-limited supply and low initial brightness. Send a walking red/green/blue pattern to verify data order and solder joints. Fit the guides and test mixed colors before scaling to all 28. Start dark in firmware and use timer/DMA for updates once the control firmware is integrated.
