# Instrument firmware development

The portable C++17/C99 runtime currently runs on macOS at 44.1 kHz. Daisy Seed Rev5/H750 and G0B1 are the deployment targets; hardware execution and capacity are unvalidated. Start with [software.md](../software.md), [requirements](../docs/instrument.md), [signal path](../docs/signal-path.md) and the relevant card in [TASKS.md](../TASKS.md).

## Where changes belong

| Change | Owner |
| --- | --- |
| Voice DSP | `src/core/`: implement `Machine` from `engine.h`; one independent instance per track |
| Existing MD synthesis | `../reference/machines/` through `md_voice_instance.*`; preserve source behavior |
| Imported synthesis | `vendor-src/` with pinned revision/license; adapter in `src/core/` |
| Sequencing, pattern edits, locks, routing, mixing | `src/core/instrument.h` |
| Buttons, encoders, tap/hold, chords, page selection | `src/core/controller.h` |
| Audio device and desktop C interface | `tools/md_live.cpp`; no musical decisions here |
| Display pixels and layouts | `../simulator/display/`; see its README |
| Browser transport and JSON projection | `../simulator/native.py`; no gestures or musical clock |

`Controller` has one serialized control owner. It submits `Command` / `CommandKind` through the bounded SPSC queue; only the audio owner mutates Instrument state. Read `InstrumentSnapshot` and `ControlView`, never live internals. Hosts supply monotonic time and session release. Keep allocation, blocking, files and network operations outside rendering.

## Add a voice

1. Implement `Machine` note-on/off, controls, reset and rendering with caller-independent state. Preserve internal DSP cadence across arbitrary callback sizes.
2. Register source in CMake. MD inventory is `voices.json` (run `tools/gen_sc_classes.py`); playable emulator labels/IDs are `machines.json`. The current three assignments are constructed in Instrument; arbitrary assignment is pending.
3. Update display metadata generation if adding a family. Run `python3 ../simulator/display/generate_metadata.py` and rebuild the display. Inventory generation is not yet unified: check IDs/labels in both inventories.
4. Test independent instances, source/trigger locks, gate/reset and chunk invariance. For extracted engines compare against pinned upstream renders; keep provenance beside source.

New effects belong in portable DSP code and Instrument routing, following signal-path.md. DaisySP is selected for new DSP primitives but is not integrated yet. Decide buffers, tails and routing before implementing the graph.

## Build and check

From repository root:

```sh
cmake -S firmware -B firmware/build/live -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=PANEL -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build/live -j 4
ctest --test-dir firmware/build/live --output-on-failure
python3 simulator/tests/native_trigger.py
```

`PANEL` needs no SuperCollider/private tables. `EFM_BD` builds the minimal offline slice; default `ALL` is the older reference and needs private TRX tables. Optional `MD_MONO2K_REFERENCE_DIR` enables pinned upstream FM comparison. Tests do not establish MCU performance or listening acceptance.

The live slice has three fixed tracks, sixteen steps and in-memory edits only. MD ROOT uses playback-rate interpolation, changing envelope duration too; no anti-alias filter yet. Drum gate release preserves one-shot tails. FM+STAT uses a local amp wrapper, not the full MONO2K chain. Seed rate qualification, storage, full effects and machine assignment remain future work.

Historical SuperCollider build/validation: [reference workflow](../docs/archive/pi-prototype/firmware-reference.md). Raspberry Pi measurements: [archive](../docs/archive/pi-prototype/results/pi-bringup/README.md). `reference/machines/pi` means Physical Modeling synthesis, not Raspberry Pi.
