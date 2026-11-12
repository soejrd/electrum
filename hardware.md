# Hardware

Current design: **Daisy Seed Rev5 + STM32G0B1RCT6**, on a custom carrier being drawn in EasyEDA Pro. Circuit baselines are documented; the captured schematic, PCB and complete instrument remain to be validated.

## Selected design

- Seed owns synthesis, sequencing, audio conversion, USB/MIDI and onboard-flash saves. G0 owns panel scanning, OLED, LEDs and master-pot readings.
- Fixed panel: 35 buttons, nine encoders, 26 RGB LEDs, OLED and 9 mm single-gang B10K pot.
- Connections: USB-C power/data, mono line input, L/R line outputs, stereo headphones, Type A TRS MIDI IN/OUT. Stereo USB audio/MIDI; sixteen internal tracks.
- 5 V / 3 A USB-C source; the on-carrier rear slide switch SW29 directly cuts power. Seed mounts on removable headers and receives protected power through an internal micro-USB pigtail.
- Seed codec plus PAM8908 headphones. Line/headphones share the mix and master control; USB recording level is independent.
- Explicit saves to Seed onboard flash; no SD, extra carrier memory, standby rail or managed shutdown.

Follow the six-task execution plan: finish/check the schematic first, then build/check the PCB. Each requested task includes its own inspection and checks.

PCB work follows the [gated restart plan](docs/hardware/tasks/pcb/05-build-pcb.md). Planning does not authorize CAD edits; an explicit request to execute a task-5 phase authorizes its placement/routing operations within the fixed-panel constraints.

PCB stack-up selected by owner: **2 layers, 1 oz copper**. Track-width/grounding guidance is in the placement guide.

## Start here

| Task | Read |
| --- | --- |
| Draw/review the schematic or hand work to agents | [Schematic plan](docs/hardware/schematic-plan.md) |
| Place components manually by designator | [PCB placement guide](docs/hardware/pcb-placement.md) |
| Place parts and count support components | [Schematic BOM](docs/hardware/bom.md) |
| Find a circuit or pin assignment | Topic table below |
| Understand the schematic/PCB task boundary | [EasyEDA workflow](docs/easyeda.md) |

## Circuit documentation

| Block | Authoritative files |
| --- | --- |
| Power | [Budget and behavior](docs/hardware/power.md), [pin-by-pin connections](docs/hardware/power-connections.md) |
| Audio and pot | [Audio](docs/hardware/audio.md) |
| USB and MIDI | [I/O](docs/hardware/io.md) |
| Panel MCU | [Controller](docs/hardware/controller.md) |
| Buttons and encoders | [Controls](docs/hardware/controls.md), [matrix CSV](docs/hardware/matrix-map.csv) |
| Display / LEDs | [Display](docs/hardware/display.md), [LEDs](docs/hardware/leds.md) |
| Pin allocation | [Seed/G0 plan](docs/hardware/pin-clock-plan.md), [G0 package-pad CSV](docs/hardware/pin-map.csv) |
| Memory and production sample rate | [Memory/runtime](docs/hardware/memory.md) |
| Revision-specific evidence | [Seed references](docs/hardware/daisy-seed-source-check.md) |

## What remains

Follow the schematic plan for pin/library checks, ERC, netlist/BOM reconciliation and handoff exports. Generic connector/control footprints must match actual parts and the fixed panel before PCB layout. Selected 44.1 kHz rate qualification, USB firmware and flash partitioning remain firmware integration work. Bench measurements follow assembly; documented allocations are not measured maxima.

[Archived designs](docs/archive/discrete-stm32/README.md) are historical, not circuit instructions for this carrier. [TASKS.md](TASKS.md) tracks assigned work.
