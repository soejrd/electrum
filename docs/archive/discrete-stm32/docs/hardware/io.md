# MIDI and USB

> **Superseded architecture — 30 October 2026.** Keep rear USB-C and TRS Type A MIDI. Preferred USB route is a protected short internal connection to Seed micro-USB; reserve D29/D30 for the all-header alternative, which needs explicit application and external-DFU bootloader support. Both stock Seed routes are Full Speed. The owner accepts stereo USB audio/MIDI, replacing the former sixteen-channel recording requirement; no HS bridge is selected. Proposed MIDI uses Seed UART4 PA0 TX / PA1 RX (physical pins 32/31), not the former H743 PC10/PC11 allocation. USB3300/ULPI wiring below is historical. See [Seed carrier plan](../../../../../hardware.md) and [source checks](../../../../hardware/daisy-seed-source-check.md).

[Hardware overview](../../../../../hardware.md) · Updated 26 October 2026.

Exact wiring and starting values: [digital support](digital-support.md), [audio/MIDI circuit](audio-io-circuit.md), [pin/clock map](pin-clock-plan.md).

## Computer USB

**STM32H743IIT6 USB HS controller + USB3300 ULPI PHY**. Target sixteen mono capture channels at 44.1 kHz/24-bit plus MIDI; physical audio remains stereo. Raw capture alone is 16.9344 Mbit/s, so keep High Speed hardware. See [audio](audio.md#future-usb-multitrack-recording).

Provide the PHY's clock, reset, supply/decoupling and complete ULPI pin allocation. Composite audio/MIDI firmware, feedback/clock synchronization, host compatibility and sustained capture remain implementation work.

Use **one USB-C port for both 5 V power and computer audio/MIDI**. Configure the port as sink/UFP; no host/OTG sourcing or PD higher-voltage negotiation is required in the baseline. A sink CC controller detects source-current capability; G0B1 gates main startup and the rear red insufficient-power LED. Current baseline requires an advertised 3 A source. See [power](power.md).

Connect A6/B6 together as D+ and A7/B7 together as D− close to the receptacle, then route one short 90 Ω differential pair through **USBLC6-2SC6 (C7519)** low-capacitance ESD protection to USB3300. USB 2.0 does not need an orientation mux; a power-only USB-C receptacle/cable cannot provide audio/MIDI. Leave unused SuperSpeed/SBU contacts unconnected as appropriate to the chosen connector. [TI connector guidance](https://www.ti.com/document-viewer/lit/html/SSZTC87/GUID-E5AE2236-6116-4C43-8618-4F4AF8947651).

VBUS sensing and any resistor networks must follow USB3300/H743/CC-controller input limits; do not connect 5 V to arbitrary MCU GPIO. Keep ESD and USB routing at the connector/PHY and define the shield connection. No USB hub IC is needed inside the instrument. While the main domain is off, the device must not falsely attach or backfeed through D+/D− or ULPI. G0B1 controls power/status; USB3300/H743 carries the audio/MIDI data.

## TRS MIDI

Keep MIDI IN and OUT with **3.5 mm TRS Type A** sockets. Use H743 **UART4, PC10 TX / PC11 RX**, at **31,250 baud**, as allocated in the [pin/clock plan](pin-clock-plan.md), so timing stays with the musical engine.

Select **Everlight H11L1S(TA) (C78589)** for isolated MIDI IN: 5 V receiver supply, Schmitt/open-collector output pulled up to main 3.3 V through 1 kΩ for H743. Use a dedicated **AO3400A (C20917)** open-drain output from regulated 3.3 V for MIDI OUT; enable UART TX inversion. The 33 Ω / 10 Ω loop resistors and gate circuit are in [audio/MIDI circuit](audio-io-circuit.md). This avoids relying on the variable USB 5 V rail for MIDI loop current. Complete the standards-compliant current-loop resistors, input protection, shield treatment and optocoupler timing before routing; test idle/startup and receiver compatibility. Preserve input isolation when routing ground and enclosure connections.

References: [MIDI TRS specification](https://midi.org/specification-for-trs-adapters-adopted-and-released), [MIDI electrical specification](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf).

## Internal link and programming

H743↔G0B1 uses a 3.3 V UART for panel events and feedback; see [controller](../../../../hardware/controller.md#main-mcu-link). Keep SWD/reset access to both MCUs. ST ROM USB DFU uses PA11/PA12/internal FS rather than USB3300/ULPI. Shared-port updates require a custom H743 bootloader; G0B1 updates need their own programming path. SWD is the initial programming and recovery baseline. [ST bootloader interface table](https://www.st.com/resource/en/application_note/an4936-migrating-applications-from-stm32f7-to-stm32h743h753-mcus-stmicroelectronics.pdf).

## Selected interface parts

| Part | JLCPCB | Stock / available order quantity |
| --- | --- | --- |
| STMicroelectronics USBLC6-2SC6 | [C7519](https://jlcpcb.com/partdetail/C7519) | 38,394 / 36,421 |
| Everlight H11L1S(TA), SMD-6 | [C78589](https://jlcpcb.com/partdetail/C78589) | Recheck live assembly stock before ordering |
| AOS AO3400A, MIDI OUT | [C20917](https://jlcpcb.com/partdetail/C20917) | Basic SMT listing; recheck live stock |
| TI SN74AHCT1G125DBVR, LED-only | [C7484](https://jlcpcb.com/partdetail/C7484) | 45,904 / 31,311 |

The USBLC6 and TI buffer counts were checked live on 26 October 2026, with SMT Economic/Standard assembly; stock is not reserved. H11L1S(TA) supersedes HCPL-0601 after the receiver-current check; its assembly inventory needs rechecking at BOM release. USBLC6 protects the USB 2.0 data pair; CC/VBUS protection is a separate power-circuit check. Follow connector-side placement and return-path guidance. The AHCT is now LED-only; MIDI OUT uses the separate MOSFET.

Primary sources: [ST USBLC6-2, USB 2.0 HS protection](https://www.st.com/resource/en/datasheet/usblc6-2.pdf), [Everlight H11L1S](https://en.everlight.com/wp-content/plugins/ItemRelationship/product_files/pdf/H11LX.pdf), [TI AHCT buffer](https://www.ti.com/lit/ds/symlink/sn74ahct1g125.pdf).

[Previous Pi I/O snapshot](../../../pi-prototype/docs/hardware/io.md).
