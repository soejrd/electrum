# Hardware proposals for review

[Hardware overview](../../hardware.md)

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

A **CH224K/D-based PD sink module** is a lower-cost candidate than a premium development breakout. It must expose/implement suitable contract and fallback handling; voltage-select pads alone do not prove that the source can deliver the required current. See [WCH's CH224 documentation](https://www.wch-ic.com/downloads/CH224DS1_PDF.html). The exact affordable converter is still unselected; require verified continuous output capability at 15 V input, within the closed enclosure, with acceptable ripple and startup behavior.

Select input protection/fuses with the actual module and wiring, rather than assigning arbitrary values now. Confirm Pico VSYS and USB-programming power arrangements as part of the final schematic, so an attached programming computer cannot unintentionally power/backfeed other rails.

## 2. Rear rocker and shutdown

**Proposal:** rocker ON requests system power; rocker OFF requests a controlled shutdown. A low-power supervisor/latch holds power while Linux flushes data and halts, then switches off Pi, audio, LEDs, and control circuitry. Its startup path must work without Linux already running. A small standby portion remains powered while a source is attached.

Use available **Pi** GPIOs for shutdown request/safe-to-cut signalling, after checking the DA7212 board's occupied pins. The Pico has no spare GPIO. A hardware latch plus a small supervisor, or a maintained-switch-compatible power controller, remains to be designed. GPIO shutdown alone halts Linux; it does not physically disconnect the supply. See [Raspberry Pi's gpio-shutdown implementation](https://github.com/raspberrypi/linux/blob/rpi-6.18.y/arch/arm/boot/dts/overlays/gpio-shutdown-overlay.dts).

Do not buy a generic momentary-toggle power module assuming a maintained rocker will work. For example, the [Pololu pushbutton switch](https://www.pololu.com/product/2813) expects particular ON/OFF control behavior; holding ON can conflict with software shutdown. Validate cold start, reboot, OFF during boot, rapid toggles, hung software, and external USB connections before committing the latch. This is the largest remaining circuit-design item.

### Assembled module candidate

A complete maintained-switch solution is available as the **[petrockblock PowerBlock](https://www.petrockblock.com/product/powerblock/)**. The manufacturer lists toggle/momentary support, a software shutdown service, switched accessory outputs, and a 5 V / 7 A continuous rating at 25°C. On 20 October 2026 the direct store listed $18.40 and stock; recheck when ordering. It is only the shutdown/power-switch stage, not a USB PD receiver or voltage converter.

**Integration caveat:** its default shutdown signal is Pi GPIO18, also used by I²S audio. Its [driver supports configurable signal pins](https://github.com/petrockblog/PowerBlock), with physical S1/S2 wiring. Use a correctly wired adapter/harness with non-conflicting GPIOs; changing a config file does not physically disconnect a conflicting header pin. Check the actual board revision and DA7212 schematic before ordering an unchanged stacked combination. Header clearance and the full-system current path must also be checked. Candidate only, not yet selected or confirmed as drop-in compatible.

The upstream PD receiver can be bought separately, for example [TinyTronics USB PD Trigger Module](https://www.tinytronics.nl/nl/power/voedingen/usb-pd/usb-pd-trigger-module), after checking its 15 V contract/current/fallback behavior. The [Pololu D24V90F5](https://www.pololu.com/product/2866) remains a documented assembled 5 V buck option, subject to enclosure thermal/current checks. These are three different functions; the PowerBlock's 5 V input must never receive negotiated 15 V directly.

## 3. Master volume potentiometer

**Proposal:** read a **10 kΩ linear potentiometer** using a presoldered **ADS1115 I²C breakout**, powered at 3.3 V. Pot ends connect to 3.3 V/GND and its wiper goes to one ADC input. This ADC measures control voltage; audio input remains on the DA7212. See [TI ADS1115 specifications](https://www.ti.com/product/ADS1115).

The breakout joins Pico GP4/GP5 alongside the OLED and MCP23017, so no additional GPIO is needed. Suggested address: 0x48 with ADDR grounded; verify the actual modules. Its other channels remain available for optional analogue controls. Budget I²C transactions so knob sampling and OLED refresh do not stall the matrix scan.

The Pico sends the knob position to the Pi. Apply a perceptual volume curve and short gain ramps to the final physical-output mix after master effects. Full counterclockwise mutes; maximum is the calibrated output level, without unintended boost. Keep outputs muted at startup until a valid knob reading arrives. Software-read volume requires a healthy control/audio process; hardware output muting is still needed for reliable startup/shutdown behavior.

Proposed future USB behavior: master volume affects physical monitoring, while individual USB recording stems retain their mix/recording levels. This is a proposed routing detail, not a previously accepted instrument rule. A real audio-path dual-gang potentiometer remains an alternative if independent analogue attenuation is preferred, but it changes the output-stage design and is not this proposal.

## 4. Optional headphone trim

**Proposal:** omit it from the first electrical revision unless needed after testing headphone loudness. Master volume already controls headphones. If added, make it a headphone-branch attenuation control after the master setting; it must not change main-line level. Leave its implementation undecided until the final output branches are chosen. A second slow ADC input is available if software-controlled headphone gain is feasible in that circuit.

## 5. Audio panel circuit

**Proposal:** use **unbalanced LEFT/RIGHT line outputs** for the first revision, plus the two ground-referenced stereo headphone sockets, all following master volume. No independent physical cue bus. Derive signals from the DA7212 headphone/analogue output, not its speaker terminals. Test loaded output level and headroom before setting gains.

Use the board's headphone driver for one socket if testing confirms its load capability, with a separate stereo driver for the second socket. A SOIC-8 **TPA6111A2D** is a candidate for the additional stage; final gain, AC coupling, protection, and mute circuit remain to be calculated. See [TI headphone amplifier documentation](https://www.ti.com/product/TPA6111A2). Determine whether line buffers are needed from the actual combined loading, desired line level, and cable drive, not simply the number of sockets.

For mono line input, connect one AUX channel through suitable protection/attenuation and keep the unused channel handled according to the board circuit. Calibrate against the intended external instruments. Exact passives and allowable input/output levels remain part of the analogue schematic.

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

1. Agree master-pot sensing and output-volume behavior.
2. Design the rocker/latch and select the actual power modules.
3. Finish audio output/input and MIDI schematics.
4. Prototype the DA7212 on the candidate OS, then validate thermal and power budgets.
5. Review USB peripheral/power isolation and final connector allocation before manufacturing.
