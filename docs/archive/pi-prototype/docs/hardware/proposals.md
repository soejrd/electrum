> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../../../hardware.md) and [current task board](../../../../../TASKS.md).

# Hardware proposals for review

> **Architecture review — 26 October 2026:** the working direction is now an MCU-based instrument; see [MCU architecture review](../../../discrete-stm32/docs/hardware/mcu-direction.md). The Pi/Pico-specific wiring, selected boards and power/shutdown proposals below describe the previous prototype and require replacement before an MCU PCB is built. Physical panel and audio requirements remain unless explicitly revised.

[Hardware overview](../../../../../hardware.md)

Working proposal, 20 October 2026. Confirmed requirements are distinguished from suggested implementations. No new component below is approved or electrically validated merely because it appears here.

## Confirmed by the owner

- Rear power control is a maintained rocker switch.
- A separate physical potentiometer is the master-volume knob, not encoder 9. Headphones follow master volume, as do the main outputs.
- A small rear headphone-only trim potentiometer is optional and undecided.
- Battery provision is only room for a complete power bank whose output plugs into the regular USB-C POWER input. No onboard cell charger, UPS, power mux, or automatic switchover is required.
- Mechanical parts and PCB construction are handled in the owner's EasyEDA project. These notes do not replace those choices.
- Raspberry Pi 4B, Pico 2, and Waveshare DA7212 Audio Board (A) remain selected. Pi OS remains unselected. Standalone SuperCollider is the first implementation target, conditional on the capacity experiment described in [software.md](../../software.md); the current voice interface targets 44.1 kHz.

## 1. Power input

**Proposal:** retain two USB-C ports, POWER and COMPUTER. Start the power prototype with a 45 W USB PD source offering 15 V/3 A, a presoldered 15 V PD sink module, and a suitably specified 5 V converter. This preserves the existing conservative 5 V/6 A capacity budget. Measure actual load before committing the converter or claiming that all of this capacity is required.

A **CH224K/D-based PD sink module** is a lower-cost candidate than a premium development breakout. It must expose/implement suitable contract and fallback handling; voltage-select pads alone do not prove that the source can deliver the required current. See [WCH's CH224 documentation](https://www.wch-ic.com/downloads/CH224DS1_PDF.html). Use the existing LM2596 HW-411 for control-only prototyping. A larger XL4016 heatsink module is the affordable whole-system candidate, subject to continuous-load verification. See [the power plan](power.md) for rails, Pico pins, capacitors and connectors.

Select input protection/fuses with the actual module and wiring, rather than assigning arbitrary values now. Confirm Pico VSYS and USB-programming power arrangements as part of the final schematic, so an attached programming computer cannot unintentionally power/backfeed other rails.

## 2. Rear rocker and shutdown

**Proposal:** rocker ON requests system power; rocker OFF requests a controlled shutdown. A low-power supervisor/latch holds power while Linux flushes data and halts, then switches off Pi, audio, and LEDs; the Pico and required control peripherals stay powered. Its startup path must work without Linux already running. A small standby portion remains powered while a source is attached.

Use available **Pi** GPIOs for shutdown request/safe-to-cut signalling, after checking the DA7212 board's occupied pins. The Pico has no spare GPIO. A hardware latch plus a small supervisor, or a maintained-switch-compatible power controller, remains to be designed. GPIO shutdown alone halts Linux; it does not physically disconnect the supply. See [Raspberry Pi's gpio-shutdown implementation](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/arch/arm/boot/dts/overlays/gpio-shutdown-overlay.dts).

Do not buy a generic momentary-toggle power module assuming a maintained rocker will work. For example, the [Pololu pushbutton switch](https://www.pololu.com/product/2813) expects particular ON/OFF control behavior; holding ON can conflict with software shutdown. Validate cold start, reboot, OFF during boot, rapid toggles, hung software, and external USB connections before committing the latch. This is the largest remaining circuit-design item.

### Lower-cost direction: reuse the Pico as the supervisor

**Owner decision:** the petrockblock PowerBlock is too expensive. It is no longer the preferred purchase. A replacement module or final switch schematic has not been selected.

**New proposal:** keep the existing Pico 2, MCP23017, and proposed ADS1115 on an unswitched control supply. Use the Pico firmware to control a high-side MOSFET stage feeding the Pi, audio board, and LED power branch. Blank the display in standby; any I²C peripherals sharing this always-powered bus need compatible power arrangements. This avoids buying a separate supervisor MCU or a complete Pi power-management HAT.

The existing GPIO allocation can accommodate this without moving encoder wires:

- MCP23017 GPA7 is an unused output: propose using it for POWER_ENABLE through an appropriate transistor/gate-driver stage. This replaces its previously documented externally-unconnected status only if this proposal is adopted. Hardware must default the power stage OFF while the expander resets or is unconfigured.
- The ADS1115 now reads master volume on AIN0; AIN1 could read a rocker voltage restricted to 0–3.3 V and AIN2 an appropriately conditioned Pi safe-to-cut signal. These are slow signals; ADC inputs can read switch/logic voltages. Leave AIN3 available for the optional trim. The [ADS1115](https://www.ti.com/product/ADS1115) has four multiplexed inputs; schedule conversions without blocking matrix scanning.
- Use the existing Pico–Pi UART to request Linux shutdown. A free Pi GPIO, checked against the audio board, can signal the kernel's final power-off stage using [gpio-poweroff](https://github.com/raspberrypi/linux/blob/rpi-6.12.y/arch/arm/boot/dts/overlays/README). Do not cut power merely when the application acknowledges the request.

Sequence: rocker ON enables the main supply; rocker OFF requests shutdown while the main supply remains enabled; the kernel safe-to-cut indication then disables it. Firmware must handle OFF during boot, deliberate reboot, rapid toggles, shutdown while the rocker remains ON, and failed Linux shutdown. Once off, require a fresh OFF→ON request rather than immediately restarting just because the rocker is still ON. Do not use an arbitrary delay as proof that storage is safe.

The switch stage could be prototyped with a P-channel MOSFET, a small NPN gate driver, and bias resistors, all in hand-solderable packages. This is an architecture proposal, not a ready-to-copy electrical schematic. Require guaranteed on-resistance at the actual gate voltage, adequate copper/thermal performance, acceptable startup inrush, and default-off biasing. A single MOSFET does not provide reverse-current blocking. Check backfeed through USB and every signal between the always-powered controls and switched Pi/audio/LED domain, particularly UART TX into an unpowered Pi. Final protection/isolation and exact parts remain to be designed.

AliExpress search terms for a **power-stage candidate** are `high side MOSFET switch module 5V 3.3V control`. No specific AliExpress module has been verified as suitable yet. Reject a module that switches only the ground return, requires 12 V to operate, or relies solely on an advertised peak-current number. A generic MOSFET module does not itself perform Linux shutdown; the Pico would supply that behavior.

Tradeoff: the Pico/control electronics and upstream PD/buck remain powered in standby. Measure standby consumption and check whether the chosen power bank keeps its output enabled. If true near-zero standby is required later, a separate latch/supervisor design is needed.

The upstream USB PD receiver and 5 V converter are separate purchases and remain unselected; replacing the PowerBlock does not replace those functions. Never feed negotiated 15 V into the 5 V switch/load domain.

## 3–5. Audio and master volume

The current audio design and remaining decisions live only in [audio.md](../../../../hardware/audio.md), including the separate audio I/O PCB and temporary Pi onboard-output prototype: one 6.35 mm headphone socket, LEFT/RIGHT line outputs, mono line input, single-gang pot/ADC, codec mute and PCB guidance. A separate headphone trim is omitted from the baseline. Board A is the current reference; the A/B comparison and open input/power checks are recorded there.

## 6. MIDI

**Proposal:** 3.5 mm TRS Type A sockets. Use a **6N137-family DIP-8 optoisolator** as the input-stage candidate and a dedicated 5 V logic-buffer current-loop output stage; do not reuse the LED buffer output. The receiver output must meet Pico 3.3 V logic levels, and both stages must follow the applicable MIDI electrical circuit rather than raw UART wiring. See [Vishay's optoisolator documentation](https://www.vishay.com/en/product/84732/) and the [MIDI electrical specification](https://www.midi.org/wp-content/uploads/wpforo/default_attachments/1709416667-ca33-MIDI-10-Electrical-Specification-Update.pdf). Resistors, enable pins, protection, and shield connections need a complete schematic and compatibility check.

## 7. USB computer connection

**Proposal:** a self-powered USB 2.0 peripheral connection to the Pi 4B USB-C interface, separate from the POWER receptacle. Resolve computer VBUS detection and isolation, Type-C CC termination, cable/extension topology, and ESD protection before routing. A plain wiring diagram joining both VBUS supplies is not sufficient. Initially validate stereo USB audio/MIDI; 32-channel recording remains a later software acceptance test. See [Raspberry Pi OTG guidance](https://pip-assets.raspberrypi.com/categories/685-app-notes-guides-whitepapers/documents/RP-009276-WP-1-Using%20OTG%20mode%20on%20Raspberry%20Pi%20SBCs).

## 8. Battery and cooling

**Battery:** reserve space and cable access for a complete bank with the required PD output profile. It connects to the same POWER inlet. No charging/UPS electronics are added to the PCB. Disconnecting one source to fit the other is allowed; no uninterrupted transfer is promised.

**Cooling proposal:** start with a suitable passive Pi 4 heatsink and enclosure ventilation, running at stock clocks. Ensure the audio board does not obstruct the heatsink or airflow. Reserve mounting/airflow space and a switched-5-V fan connection so a quiet fan can be added if testing requires it. Do not drive a fan from a GPIO.

Measure temperature and audio underruns with the intended synthesis/effects workload in the closed enclosure. Aim for margin below thermal throttling; use roughly 75°C as an initial design target, not a guaranteed operating temperature. If passive cooling cannot maintain margin, add a quiet fan and check acoustic/electrical noise. See the [official cooling application note](https://pip-assets.raspberrypi.com/categories/685-app-notes-guides-whitepapers/documents/RP-003608-WP-2-Cooling%20a%20Raspberry%20Pi%20device.pdf).

## 9. OS and storage proposal

Start with **Raspberry Pi OS Lite, 64-bit**, with no desktop on the instrument. Test the current supported image with the DA7212 board first and record a known-good image/kernel combination. Do not promise board compatibility solely because the OS supports Pi 4. Official [OS images](https://www.raspberrypi.com/software/operating-systems/) and [SuperCollider's Pi build notes](https://github.com/supercollider/supercollider/blob/develop/README_RASPBERRY_PI.md) provide the starting references.

For the standalone SuperCollider implementation target, use its documented Linux audio path (JACK for the initial experiment), **44.1 kHz**, and conservative buffers before tuning latency. This follows the supplied DSP voice interface; 48 kHz is not an interchangeable default. Boot the instrument through systemd services; retain SSH for development. Pi capacity and DA7212 board compatibility remain to be measured; the host implementation language is not selected here.

Use a reputable high-endurance microSD, initially **32 GB or 64 GB**, sized for the OS and saved patterns; sample storage can be revisited later. Keep read/write operation during development. After the save/update design is established, consider a read-only OS root with a separate writable project area and atomic save/recovery behavior. [Raspberry Pi's filesystem resilience guidance](https://pip-assets.raspberrypi.com/categories/685-whitepapers-app-notes/documents/RP-003610-WP/Making-a-more-resilient-file-system) describes overlay-filesystem options. This does not remove the need for orderly shutdown while writing user data.

## Review order

1. Capture the single-gang ADC volume-control and output-driver schematics.
2. Design the rocker/latch and select the actual power modules.
3. Finish audio output/input and MIDI schematics.
4. Prototype the DA7212 on the candidate OS, then validate thermal and power budgets.
5. Review USB peripheral/power isolation and final connector allocation before manufacturing.
