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
cmake -S firmware -B firmware/build/live -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=MDKIT -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build/live -j 4
ctest --test-dir firmware/build/live --output-on-failure
python3 simulator/tests/native_trigger.py
```

`PANEL` needs no SuperCollider/private tables. `EFM_BD` builds the minimal offline slice; default `ALL` is the older reference and needs private TRX tables. Optional `MD_MONO2K_REFERENCE_DIR` enables pinned upstream FM comparison. Tests do not establish MCU performance or listening acceptance.

The live slice has three fixed tracks, sixteen steps and in-memory edits only. MD ROOT uses playback-rate interpolation, changing envelope duration too; no anti-alias filter yet. Drum gate release preserves one-shot tails. FM+STAT uses a local amp wrapper, not the full MONO2K chain. Seed rate qualification, storage, full effects and machine assignment remain future work.

Historical SuperCollider build/validation: [reference workflow](../docs/archive/pi-prototype/firmware-reference.md). Raspberry Pi measurements: [archive](../docs/archive/pi-prototype/results/pi-bringup/README.md). `reference/machines/pi` means Physical Modeling synthesis, not Raspberry Pi.

## Machine picker

SHIFT + SYNTH opens the selected track's machine picker. UP/DOWN or LEVEL/DATA selects a row, YES/RIGHT enters a folder or assigns a machine, NO/LEFT goes back (at root it cancels). MD offers all 30 local clones (8 EFM, 9 PI, 13 TRX); M2K offers the twelve agreed synth machines. The MD list scrolls as you navigate. The left waveform is a static illustration, not a live audio visualizer.

Assignment resets voice state, source controls to 64 and source locks; it preserves trigs, trigger controls/locks and mute. All 31 candidate instances per track are preallocated, so assignment does not allocate in the audio callback. Current machine construction/catalog in Instrument and picker rows in Controller/display must be updated together when integrating another voice. Terminal regression: `python3 simulator/tests/native_picker.py`.

The live launcher uses `MD_VOICE_SET=MDKIT`, requiring the existing private headers in `reference/out`. These remain local and are not regenerated or committed. `PANEL` and `EFM_BD` remain minimal offline builds. Full emulator catalog/registry/CMake sources are generated with `python3 firmware/tools/gen_emulator_catalog.py` from the C descriptors; then run `sh simulator/display/build.sh`. `voices.json` remains the older SC subset, not the complete emulator inventory. Preallocating every machine is a desktop strategy; Seed memory allocation still needs qualification.

Inside MD, the picker has family (TRX/EFM/PI) and voice (BD/SD/etc.) columns. LEFT/RIGHT changes focus; UP/DOWN or DATA moves within the focused column. Switching families retains the voice type where available, otherwise selects the first voice. YES loads the selected machine from either column; NO returns to the root folders. The underlined heading marks the focused column.

## Mute window

SHIFT+TRIG immediately toggles that track outside the window. SHIFT+TRACK opens MUTE; NO closes it. The window overlays the current view and intercepts editing. TRIG toggles immediately inside it; hold SHIFT and press TRIG to prepare changes, then release SHIFT to apply the entire batch. Squares are active tracks, `-` muted, `+` prepared unmute and `X` prepared mute. Cancel/disconnect discards prepared operations. Sixteen runtime tracks are available; tracks 4–16 begin with empty patterns.

Windows are independent of pages: `Window` in Controller owns modal input, `ControlView` publishes window/pending state, and the C renderer composes the overlay after drawing the base view. Add future windows through this same path. Audio-owned mute batches use one typed command. Terminal regression: `python3 simulator/tests/native_mute.py`.

## Interaction state and recovery

Controller uses explicit `View` and `Window` states; musical state remains in Instrument. A modal window has one session owner. Only that session sees/uses its modal input routing. Opening a new modal cancels the previous prepared operations; opening MUTE is idempotent. `open_mute` / `close_window` own entry/exit cleanup. NO, release, cancellation and session expiry discard pending operations; only a real SHIFT-up commits the owning session's prepared batch. Release never changes musical mute state.

When adding windows, define transitions and input consumption before rendering. Keep base-view state independent, consume modal inputs before page gestures, and cancel pre-existing step holds on entry. Test normal exit, repeated entry, lost release, expiry, reopen and concurrent sessions. Window state must not survive its input session. Add a small transition table here for each new interaction; a state-machine library is not currently required.

| Event | Result |
| --- | --- |
| SHIFT+TRACK | Open session-owned MUTE; cancel stale preparation |
| TRIG in MUTE | Immediate mute toggle |
| SHIFT+TRIG in MUTE | Prepare toggle |
| SHIFT release | Commit prepared mask as one command |
| NO / cancel / release / expiry | Close and discard preparation |
| New browser session | No inherited window or held modifiers |

Terminal recovery regression: `python3 simulator/tests/native_reconnect.py`. Run it alongside native_mute.py, native_picker.py and native_trigger.py after changing input/session handling. These checks do not replace owner listening/browser acceptance.

Machine selection uses simultaneous columns: MD → TRX/EFM/PI → voice; M2K → synth machine. LEFT/RIGHT moves focus, UP/DOWN or DATA changes the focused selection. YES loads the selected machine from any column; NO moves left or exits from the first column. Active selection is filled with a dot; inactive selections are underlined. The original sidebar remains visible. Geometry follows the supplied design: 7px header, 28×9px items with 1px vertical gaps, and a proportional scrollbar.

Opening machine selection focuses the final column and resolves the selected track's assigned machine into folder, family and voice. LEFT/RIGHT navigates columns; YES confirms from any column. Changing family preserves the voice type where present (otherwise selects its first voice).

M2K catalog: GND-SIN/NOIS/PERC, SID-6581, FM+STAT/PAR/DYN, SWAV-SAW/PUL/ENS, DIGI-WAV and VOX-6. New adapters live in `core/mono_synth.*` and `vendor-src/mono2k/synth.c`; FM+STAT retains its original adapter. Catalog generation derives source controls from the extracted case comments. Preserve the enum/model map when adding machines. See the vendor README for mono side-output, original 32-wave DIGI bank, upstream reserved VOX controls and hard-trigger limitations. Seed cost/memory remains unqualified.
