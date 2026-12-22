# Electrum

Standalone sixteen-track drum machine inspired by the Elektron Machinedrum. Daisy Seed Rev5 (STM32H750) runs audio and sequencing; an STM32G0B1RCT6 runs the panel. Hardware is largely drawn; current focus is **firmware**.

- Status and overview: [README.md](README.md). Where things live: [FILEMAP.md](FILEMAP.md). Vocabulary: [GLOSSARY.md](GLOSSARY.md). Open work: [TASKS.md](TASKS.md).
- Firmware rules, build and checks: [firmware/CLAUDE.md](firmware/CLAUDE.md) (loaded automatically when working under `firmware/`).
- Hardware entry point: [hardware.md](hardware.md).

## How the owner works (22 December 2026)

- **The board is the product.** The owner plays and tests on the device and no longer uses the desktop emulator. Build a feature for the Seed and panel first; it is finished when it runs there. Do not add features to the Python host or browser panel (`simulator/*.py`, `app.js`), do not keep them in step, and do not test in a browser. `simulator/display/` is different: that renderer runs on the panel.
- Load the board with `firmware/scripts/flash-board.py`. Encoders and the volume pot are not fitted yet, so give new functions a way to be reached with buttons.
- **Branches:** daily work goes on `develop`. `main` is the version that works on the board; it changes only through a pull request from `develop` that the owner asks for. The repository is public.

## Repository layout

| Path | What |
| --- | --- |
| `firmware/src/core/` | Portable C++17 runtime (instrument, controller, machines, pattern codec, FX) shared by desktop and Seed |
| `firmware/src/md_voice_*` | C adapter around the reference MD voices in `reference/machines/` |
| `firmware/seed/` | Daisy Seed targets (libDaisy Makefile builds) |
| `firmware/tools/` | Desktop hosts and generators (`md_live.cpp`, `gen_emulator_catalog.py`, …) |
| `firmware/tests/` | CTest C/C++ tests |
| `firmware/vendor-src/` | Tracked imported third-party sources (DaisySP subset, MONO2K, Hortator, 8W8 TR-808 circuits) with licenses/provenance |
| `firmware/vendor/` | **Ignored** local toolchain checkouts (libDaisy, Arm GNU toolchain, SuperCollider). Never commit |
| `simulator/` | Desktop emulator, no longer used by the owner: Python host (`native.py`), browser panel, shared display renderer (`display/`) and terminal regressions (`tests/`) |
| `reference/` | Manuals, datasheets and MD voice sources; `reference/out/` holds private tables |
| `hardware/`, `docs/hardware/`, `scripts/hardware/` | EasyEDA/PCB/enclosure sources and circuit documentation |
| `docs/archive/` | Historical evidence only; not current specification |

## Working rules

- Preserve existing uncommitted work outside the task. The owner often has work in progress in the tree; do not stage, revert or reformat it.
- If something is unclear, make at most two targeted attempts to resolve it from project evidence, docs or tools. If still unresolved, ask a concise question saying what you tried and what is needed. Stop dependent work and continue only independent work. Do not guess or keep retrying.
- Keep each decision in its owning document (circuit doc, firmware README, page design, requirements). Indexes link to details; do not add parallel proposal/status/findings files or a running diary. Archive files are history, not specification.
- Clearly distinguish specified behavior, desktop/CAD checks and measured hardware results. Desktop success is not hardware evidence; say which one you ran.
- Preserve the fixed panel and selected architecture unless the owner asks to change them.
- Choose one bounded task from TASKS.md before implementing; settle its open behavior with the owner first.

## Hardware work

- Start at [hardware.md](hardware.md). For EasyEDA drawing/review follow [schematic-plan.md](docs/hardware/schematic-plan.md) and the circuit documents it names; reconcile the BOM and pin maps when changing connections.
- Before any EasyEDA Copilot/MCP/CLI work, read the [agent operating rules](docs/easyeda.md#agent-operating-rules). Serialize editor commands; a timeout/disconnect has an unknown outcome, so never replay it automatically.
- Schematic tasks stay on the existing single sheet; PCB/panel inspection and footprint/mechanical work only for a separately requested PCB task. Execute only the requested block-level task and update its short Result section.

## Large files

CAD sources and exports (`*.eprj2`, `*.step`, `*.obj`, enclosure `*.sc`) use Git LFS; see `.gitattributes`.
