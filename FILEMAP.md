# File map

## Hardware

| Path | Purpose |
| --- | --- |
| `hardware.md` | Hardware entry point, selected architecture and topic index |
| `docs/hardware/schematic-plan.md` | Six block-level schematic/PCB tasks and reporting rules |
| `docs/hardware/tasks/schematic/` | Four schematic tasks, each with checks and a short Result section |
| `docs/hardware/tasks/schematic/03/` | Task 3 preparation and six gated batches; exact edit data under `evidence/` |
| `docs/hardware/tasks/pcb/` | Gated PCB restart (geometry/rules, floorplan, routing proof, completion) and release checks |
| `docs/hardware/tasks/completed/` | Completed A1/A2 findings and preserved netlist evidence |
| `docs/hardware/pcb-placement.md` | Manual placement by designator: local owner/pin, priority and routing cautions |
| `docs/hardware/bom.md` | Circuit parts plus assembly-classification summary |
| `docs/hardware/jlc-assembly.md`, `sourcing/` | Full exported-BOM Basic/Extended audit and dated catalogue evidence |
| `scripts/hardware/audit_jlc_bom.py` | Refresh classification by exact C-code; never changes CAD |
| `docs/hardware/power*.md` | Supply budget/operation and exact power connections |
| `docs/hardware/audio.md`, `io.md` | Analogue, headphone, USB and MIDI wiring |
| `docs/hardware/controller.md`, `controls.md` | Panel MCU support and input circuits |
| `docs/hardware/display.md`, `leds.md` | Display and RGB support circuits |
| `docs/hardware/pin-clock-plan.md` | Seed header/G0 functional allocation |
| `docs/hardware/pin-map.csv`, `matrix-map.csv` | Package pads and switch intersections |
| `docs/hardware/memory.md` | Seed storage and runtime-rate constraints |
| `docs/hardware/daisy-seed-source-check.md` | Revision-specific source references |
| `docs/easyeda.md` | Current schematic workflow and boundary with later PCB work |
| `reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf` | Manufacturer-authored Rev5 schematic/mechanics |

## Firmware

| Path | Purpose |
| --- | --- |
| `firmware/README.md` | Development entry point: current runtime, ownership, build and checks |
| `firmware/CLAUDE.md`, `firmware/scripts/check.sh` | Agent rules and one-command build/test |
| `firmware/requirements.md` | Intended behavior, signal path and open decisions |
| `docs/firmware/signal/fx-mod-mixer.md` | FX, two LFO pages, mixer/master behavior and checks |
| `docs/firmware/signal/amp.md` | AMP page layout, audition behavior and checks |
| `TASKS.md` | Remaining work; hardware details stay in circuit/task documents |
| `firmware/src/core/`, `firmware/tools/` | Portable runtime and desktop/offline hosts |
| `firmware/src/core/pattern.*`, `simulator/storage.py` | Portable pattern codec/restore points and desktop durable file adapter |
| `firmware/machines.json` | Generated playable catalog (MD and M2K) |
| `firmware/vendor-src/mono2k/` | Imported engines, license and provenance |
| `firmware/vendor-src/8w8/` | TR-808 voice circuits from 8W8 (GPL-3.0 + attribution terms), float-converted by `firmware/tools/vendor_8w8.py`; wrapped by `firmware/src/core/tr808.*` |
| `firmware/docs/dependency-audit.*` | Generated private-table dependency inventory |
| `firmware/g0/` | Panel STM32G0B1 bench programs: LED/power test, light show with button test, OLED diagnosis screens, shared `common/` |
| `firmware/seed/g0-flasher/` | Seed program that loads the panel STM32 through USB-C |
| `firmware/seed/instrument/`, `firmware/g0/instrument/` | The instrument on the board: program beats with the panel buttons ([use](firmware/seed/instrument/README.md)) |
| `firmware/seed/panel-beat/` | Both chips together: step buttons play sixteen TRX beats; includes the panel loader |
| `firmware/seed/voice-bench/` | Seed program that plays every MD and MONO2K/FM+ voice in turn and reports its share of the audio time ([use](firmware/seed/voice-bench/README.md)) |
| `firmware/tests/` | Native checks |
| `simulator/README.md` | Emulator launch and controls |
| `simulator/display/README.md` | Shared display renderer and binary contract |
| `simulator/voice-lab/` | Browser A/B of a voice: desktop (exact) against the trimmed Seed build, with knobs, crossfader and A−B ([use](simulator/voice-lab/README.md)) |
| `simulator/drive-ab/` | Drive section of the Filter A/B listening page: the drive types of the last round against the ones in `core/drive.h`, built with `build.sh` |
| `reference/` | Source voices, manuals and datasheets |
| `docs/archive/` | Historical hardware/prototype evidence; not current instructions |
