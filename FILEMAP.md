# File map

## Hardware

| Path | Purpose |
| --- | --- |
| `hardware.md` | Hardware entry point, selected architecture and topic index |
| `docs/hardware/schematic-plan.md` | EasyEDA drawing order, agent handoff and check criteria |
| `docs/hardware/bom.md` | Per-circuit parts, quantities, values and ratings |
| `docs/hardware/power*.md` | Supply budget/operation and exact power connections |
| `docs/hardware/audio.md`, `io.md` | Analogue, headphone, USB and MIDI wiring |
| `docs/hardware/controller.md`, `controls.md` | Panel MCU support and input circuits |
| `docs/hardware/display.md`, `leds.md` | Display and RGB support circuits |
| `docs/hardware/pin-clock-plan.md` | Seed header/G0 functional allocation |
| `docs/hardware/pin-map.csv`, `matrix-map.csv` | Package pads and switch intersections |
| `docs/hardware/memory.md` | Seed storage and runtime-rate constraints |
| `docs/hardware/daisy-seed-source-check.md` | Revision-specific source references |
| `docs/easyeda.md` | Linked PCB workflow and mechanical checks |
| `reference/Daisy_Seed_datasheet_v1.0.5_Rev5.pdf` | Manufacturer-authored Rev5 schematic/mechanics |

## Software and product

| Path | Purpose |
| --- | --- |
| `TASKS.md` | Work queue and dependencies |
| `software.md`, `docs/software-reuse.md` | Runtime direction and reusable code boundaries |
| `firmware/README.md` | SuperCollider plugin, C voices and firmware reference workflow |
| `firmware/tests/`, `firmware/results/` | Verification procedures and recorded results |
| `simulator/README.md` | Browser panel and bridge |
| `simulator/display/README.md` | Shared C display renderer |
| `docs/instrument.md`, `docs/signal-path.md` | Instrument behavior and signal flow |
| `reference/` | Manuals, panel artwork and source/reference voices |
| `docs/archive/` | Retired designs; consult only for explicit historical comparisons |
