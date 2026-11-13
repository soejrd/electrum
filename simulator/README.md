# Native browser-panel emulator

Run from the repository root on macOS:

```sh
simulator/start.sh
```

Open http://127.0.0.1:8766/simulator/ yourself. Requires CMake, Apple C/C++ tools and Python 3; no SuperCollider or pip packages. Ctrl-C stops the emulator. Closing the browser leaves audio running. Restart loses edits. The launcher refuses an occupied port.

## Controls

- PLAY/STOP control transport. RECORD switches between track selection and step editing.
- Default buttons 1–3 select EFM-BD, EFM-SD and FM+STAT. While editing use TRACK + 1–3; SHIFT + TRACK + 1–3 mutes.
- In RECORD, tap a step under 0.5 seconds to toggle it. Hold steps and turn encoders for locks; longer holds do not toggle. Disabling a trig clears both lock banks.
- SYNTH uses A–H for source controls. TRIGGER uses A–D: ROOT (MIDI 0–127), VEL (0–127), LEN (1–127, units of 1/16 step), COND (0–100%). E–H are inactive. Source/trigger locks remain separate.
- LEVEL/DATA changes tempo. PERFORM, SETTING, other pages and MASTER are not connected yet.

## Development

Read [firmware development](../firmware/README.md) for portable ownership and feature placement. `native.py` loads the native library, manages transport sessions/sequence deduplication and projects snapshots to JSON. Gestures live in C++ Controller; musical state and timing live in Instrument. Keep browser code free of musical decisions.

`app.js` handles physical input and panel feedback; `connection.js` handles requests/reconnect, `manifest.js` defines hit regions, `style.css` defines presentation. Artwork is `../reference/md-controller-0.40.svg`. The SYNTH physical ID remains `source`. Display pixels come from the [shared C renderer](display/README.md).

Terminal checks:

```sh
python3 -m py_compile simulator/native.py simulator/bridge.py
python3 simulator/tests/native_trigger.py
sh simulator/display/build.sh
node simulator/display/test.mjs
```

Leave browser/listening acceptance to the owner when requested. Historical SC interaction suites are not native acceptance tests. `start-sc.sh` runs the retained comparison reference; [historical notes](../docs/archive/pi-prototype/simulator-reference.md).

## Machine picker

SHIFT + SYNTH opens the selected track's machine picker. UP/DOWN or LEVEL/DATA selects a row, YES/RIGHT enters a folder or assigns a machine, NO/LEFT goes back (at root it cancels). MD offers all 30 local clones (8 EFM, 9 PI, 13 TRX); M2K offers the twelve agreed synth machines. The MD list scrolls as you navigate. The left waveform is a static illustration, not a live audio visualizer.

Assignment resets voice state, source controls to 64 and source locks; it preserves trigs, trigger controls/locks and mute. All 31 candidate instances per track are preallocated, so assignment does not allocate in the audio callback. Current machine construction/catalog in Instrument and picker rows in Controller/display must be updated together when integrating another voice. Terminal regression: `python3 simulator/tests/native_picker.py`.

The live launcher uses `MD_VOICE_SET=MDKIT`, requiring the existing private headers in `reference/out`. These remain local and are not regenerated or committed. `PANEL` and `EFM_BD` remain minimal offline builds. Full emulator catalog/registry/CMake sources are generated with `python3 firmware/tools/gen_emulator_catalog.py` from the C descriptors; then run `sh simulator/display/build.sh`. `voices.json` remains the older SC subset, not the complete emulator inventory. Preallocating every machine is a desktop strategy; Seed memory allocation still needs qualification.

Inside MD, the picker has family (TRX/EFM/PI) and voice (BD/SD/etc.) columns. LEFT/RIGHT changes focus; UP/DOWN or DATA moves within the focused column. Switching families retains the voice type where available, otherwise selects the first voice. YES loads the selected machine from either column; NO returns to the root folders. The underlined heading marks the focused column.

## Mute window

SHIFT+TRIG immediately toggles that track outside the window. SHIFT+TRACK opens MUTE; NO closes it. The window overlays the current view and intercepts editing. TRIG toggles immediately inside it; hold SHIFT and press TRIG to prepare changes, then release SHIFT to apply the entire batch. Squares are active tracks, `-` muted, `+` prepared unmute and `X` prepared mute. Cancel/disconnect discards prepared operations. Sixteen runtime tracks are available; tracks 4–16 begin with empty patterns.

Windows are independent of pages: `Window` in Controller owns modal input, `ControlView` publishes window/pending state, and the C renderer composes the overlay after drawing the base view. Add future windows through this same path. Audio-owned mute batches use one typed command. Terminal regression: `python3 simulator/tests/native_mute.py`.

Machine selection uses simultaneous columns: MD → TRX/EFM/PI → voice; M2K → synth machine. LEFT/RIGHT moves focus, UP/DOWN or DATA changes the focused selection. YES loads the selected machine from any column; NO moves left or exits from the first column. Active selection is filled with a dot; inactive selections are underlined. The original sidebar remains visible. Geometry follows the supplied design: 7px header, 28×9px items with 1px vertical gaps, and a proportional scrollbar.

Opening machine selection focuses the final column and resolves the selected track's assigned machine into folder, family and voice. LEFT/RIGHT navigates columns; YES confirms from any column. Changing family preserves the voice type where present (otherwise selects its first voice).

M2K catalog: GND-SIN/NOIS/PERC, SID-6581, FM+STAT/PAR/DYN, SWAV-SAW/PUL/ENS, DIGI-WAV and VOX-6. New adapters live in `core/mono_synth.*` and `vendor-src/mono2k/synth.c`; FM+STAT retains its original adapter. Catalog generation derives source controls from the extracted case comments. Preserve the enum/model map when adding machines. See the vendor README for mono side-output, original 32-wave DIGI bank, upstream reserved VOX controls and hard-trigger limitations. Seed cost/memory remains unqualified.
