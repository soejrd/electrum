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

## Software and product

| Path | Purpose |
| --- | --- |
| `TASKS.md` | Work queue and dependencies |
| `software.md`, `docs/software-reuse.md` | Runtime direction and reusable code boundaries |
| `firmware/README.md` | Feature placement, portable ownership and build/check workflow |
| `firmware/src/core/`, `firmware/tools/md_core_render.cpp` | Portable Instrument/Controller, machine adapters and offline WAV host |
| `firmware/tests/`, `firmware/results/` | Verification procedures and recorded results |
| `simulator/README.md` | Browser panel and bridge |
| `simulator/display/README.md` | Shared C display renderer |
| `docs/instrument.md`, `docs/signal-path.md` | Instrument behavior and signal flow |
| `reference/` | Manuals, panel artwork and source/reference voices |
| `docs/archive/` | Retired designs; consult only for explicit historical comparisons |
