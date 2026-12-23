# Firmware

Start the macOS emulator with `simulator/start.sh`; see [controls](../simulator/README.md). The portable runtime runs at 44.1 kHz with sixteen tracks, up to 64 steps, 30 MD drum machines, twelve M2K synth machines, the BOHM_KICK engine and sixteen TR-808 voices. SOURCE/TRIGGER and both FILTER pages plus AMP, FX, two MOD/LFO pages and the mixer, per-hit locks, machine assignment and muting work. The active pattern now has desktop save/reload and working-state recovery.

Daisy Seed Rev5/STM32H750 runs the instrument; STM32G0B1RCT6 handles the panel. Neither target has been validated on hardware. Intended behavior and routing live in [requirements.md](requirements.md); remaining work lives in [TASKS.md](../TASKS.md).

## Code ownership

| Change | Location |
| --- | --- |
| Sequencing, pattern state, locks, routing and mix | `src/core/instrument.h` |
| Gestures, pages, picker and modal windows | `src/core/controller.h` |
| Machine interface and adapters | `src/core/engine.h`, other files in `src/core/` |
| Existing MD synthesis and instance wrapper | `../reference/machines/`, `src/md_voice_instance.*` |
| Imported M2K synthesis and provenance | [vendor-src/mono2k](vendor-src/mono2k/README.md) |
| Pattern data, JSON validation and restore-point policy | `src/core/pattern.*` |
| Desktop durable files | `../simulator/storage.py` |
| macOS AudioQueue and desktop C interface | `tools/md_live.cpp` |
| HTTP sessions and snapshot-to-JSON projection | `../simulator/native.py` |
| Project and preset files, working state on disk | `../simulator/projects.py`, `../simulator/storage.py` |
| Display layouts and pixels | [../simulator/display](../simulator/display/README.md) |

Controller has one serialized control owner and sends typed commands through a bounded SPSC queue. Only the audio owner mutates Instrument; hosts read published snapshots. Keep allocation, locks, files, flash writes and network operations outside rendering. Hosts provide monotonic input time, ordering and session release; disconnect must discard held inputs and pending gestures without replaying edits. Desktop ABI/display bytes are not the final UART protocol.

Seed will use libDaisy hardware adapters around the same core. G0 scans controls and renders semantic display/LED state; musical state and sample timing stay on Seed. DaisySP supplies the modal resonator SVF; the track filter uses local reductions of DaisySP's Svf and OnePole arithmetic (drive 0, low/high outputs). For Seed CPU, the per-track chain avoids per-sample library math: filter coefficients are recomputed only when cutoff or resonance changes, a filter stage at its neutral endpoint is not run (on re-engaging, the high-pass starts from rest and the low-pass from the steady state of its input, so very resonant edges ring slightly differently than when the stage kept running), LFOs keep a 64-bit fixed-point phase (one cycle = 2^40) and apply their steps only when read (exactly equal to stepping every sample; tested in `mix_fx`), and drive curves, tremolo, envelope curves, the compressor gain and filter coefficients use `core/fast_math.h` (errors below 1e-6, tested by `fast_math`). TrackFx also has a block `process(io,n)` that runs the resonator and filter span by span between 16-sample control points with state in registers; it matches per-sample `process()` (tested in `track_fx`) when controls change only between blocks. Sends, the resonator delay loops and unmodulated LFOs are bit-identical to the plain forms. Preserve existing MD/M2K engines and internal processing cadence.

## Build and checks

From the repository root:

```sh
cmake -S firmware -B firmware/build/live -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=MDKIT -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build/live -j 4
ctest --test-dir firmware/build/live --output-on-failure
python3 simulator/tests/native_trigger.py
python3 simulator/tests/native_picker.py
python3 simulator/tests/native_mute.py
python3 simulator/tests/native_reconnect.py
python3 simulator/tests/native_storage.py
python3 simulator/tests/native_projects.py
python3 simulator/tests/native_filter.py
python3 simulator/tests/native_amp.py
python3 simulator/tests/native_mix_fx.py
python3 simulator/tests/native_fx_setup.py
```

`MDKIT` requires private headers already present in `reference/out`; do not fabricate, regenerate or commit replacements. `PANEL` (EFM-BD/SD) and `EFM_BD` provide builds without private tables or SuperCollider. Default `ALL` is the older SC subset. The generated [dependency audit](docs/dependency-audit.md) lists table requirements.

Optional `-DMD_MONO2K_REFERENCE_DIR=/path/to/mono2k` enables oscillator comparisons against the pinned upstream checkout named in the vendor README. Clear it with `-DMD_MONO2K_REFERENCE_DIR=` if unavailable. These tests establish bounded parity, not full preset equivalence, listening acceptance or Seed capacity.

## Adding machines and interactions

Implement `Machine` with independent state, note/gate/control/reset operations and chunk-invariant rendering. Register sources and update `tools/gen_emulator_catalog.py` for new machine/model mappings. Run:

```sh
python3 firmware/tools/gen_emulator_catalog.py
sh simulator/display/build.sh
node simulator/display/test.mjs
```

The generator owns `machines.json`, `src/core/catalog.h`, the MDKIT registry and CMake source list; display generation consumes that catalog. Keep imported source notices and pinned provenance beside the source. Test duplicate instances, assignment/reset, source/trigger locks, gate release and callback-size independence.

Pages and modal windows belong in Controller and the shared display renderer. Define input consumption and entry/exit transitions; cancel held-step edits on modal entry. MUTE has one session owner: SHIFT-up commits its prepared batch, while NO/cancel/release/expiry discards it. Repeated entry is idempotent; new sessions inherit no window or held modifiers. Run all four interaction regressions after changing this behavior.

## Pattern storage

Schema 15 stores sixteen tracks of 16, 32, 48 or 64 steps (pages behind the last used one are left out), pattern and track lengths and speeds, CHANGE, RESET and swing (`src/core/step_clock.h`), stable `md:`/`m2k:` machine keys, eight source bases/locks, eight trigger bases/locks, eight filter, eight resonator and eight AMP bases/locks, track FX, two LFOs, mixer levels, master/compressor and shared delay/reverb bases and locks, ACCENT and SLIDE step patterns (hexadecimal, one bit for each step) with the accent level, pattern mutes, tempo and an ASCII pattern name (up to 32 characters). Absent locks are JSON `null`. Unknown versions/machines/fields, wrong dimensions, duplicate keys, invalid types/ranges and oversized files are rejected before live state changes. Schemas 1–14 have sixteen steps and get length 16, speed 1× and swing 50%. Schemas 1–11 convert LEN and COND to the nearest current option and take defaults for the other trigger values. Schemas 1–10 introduce empty ACCENT/SLIDE patterns. Schemas 1–9 take neutral BIAS and TONE and map the old drive types. Schemas 1–8 introduce default shared delay/reverb settings without shared locks; schema 8 loads with drive type SOFT. Schemas 1–7 introduce neutral FX/LFO/mixer/master defaults and no new locks. Schemas 1–4 introduce default AMP values; schemas 5/6 migrate the earlier AMF encoding to the half-note–3 kHz range. Schema 1 introduces default filter/resonator values. Schemas 2/3 merge HP/LP resonance by maximum, keep B-ENV as ENV, initialize DELAY/DRIVE to zero and EXCITE to unity (64), and discard obsolete control locks after validation. Filter integers use the absolute base/width mapping. Future field changes require a deliberate schema update. The codec accepts at most 1 MiB; desktop storage also bounds the checksummed envelope to 256 KiB.

The portable core owns captures, atomic replacement and temporary/permanent restore points. One bounded transfer slot is ordered with normal commands; JSON parsing and file work stay on the control owner. Reload preserves play/stop state, transport phase and current global mutes. Kit reload changes track sounds, FX/LFOs, mixer and master/compressor bases; sequence reload changes tempo, trigs and locks. Track page/preset reload changes only its selected track sound data; mixer/master page reload scopes are documented in the page design.

A project (`src/core/project.h`) is eight banks of sixteen patterns, each with its working copy, its saved copy and its temporary restore point. `Instrument::queue_pattern` changes the playing pattern: at the end of the pattern (or as CHANGE and RESET say) while playing, at once while stopped. A new choice replaces a waiting one. Sounds ring on until their track's next hit in the new pattern; the pattern that was left goes back to the control owner with its last edits. A new project has the sixteen TRX beats of the board in bank A; their swing is the pattern's. A preset is a machine with its SYNTH, FILTER, RESONATOR, AMP, FX and LFO settings, without level, TRIGGER settings or steps.

Desktop storage defaults to ignored `firmware/state/` (`python3 simulator/native.py --data-dir /path` overrides it). `simulator/projects.py` owns the files: `project-001`…`128` (name, write protection, global mutes, patterns), `presets` (up to 2048), and the working state (`work`, plus one file for each pattern that differs from the saved project). Working state checkpoints every 0.5 seconds and at clean exit; projects change only on explicit save. Loading a project replaces the working state and stops playback. On the first start without a project, project 1 is made with the beats; an earlier single pattern is copied to B01 and its files stay as they were. Each file has two checksummed generations, temp-file/fsync/rename commits and directory sync. Startup chooses the newest schema-valid copy; if neither is valid it reports an error and leaves files intact. One process may own a storage directory. Recent edits after the last checkpoint can be lost on abrupt termination; Seed power-loss recovery is unvalidated.

Temporary snapshots clear on restart and when a project is loaded. The Seed has the same projects, in its own compact format in flash ([saving on the board](seed/instrument/README.md#saving)); the Seed also has the preset library, and preset locks and a kit library that the desktop host does not have. Panel controls: [emulator](../simulator/README.md).

## Current limits

- MD note pitch uses playback-rate interpolation, including envelope-time changes, without an anti-alias filter. Drum gate release preserves one-shot tails.
- M2K uses a local attack/release/velocity wrapper; stereo side output, full upstream effects/amp chain, legato and glide are absent. See vendor notes for SID routing, DIGI bank and reserved VOX controls.
- BOHM_KICK (`src/core/bohm_kick.*`, original code written from the Bohm manual's documented behaviour; listed in the second picker folder, pattern key `bohm:BOHM_KICK`) exposes PTCH, CURV, COLR, ATK, SUS, LEN, TDEC, TTON on SOURCE A–H. Its FX section (TUBE, BASS, SOFT, HARD, WAVEFOLD, BITCRUSH, DECIM; amount 0 = off) is built in but has no encoders yet: it waits for a second SOURCE page (pattern schema, snapshot and display work) and runs at amount 0 until then. The curves and times are first-pass choices, not tuned by ear.
- TR-808 voices `808_BD` … `808_CY` (`src/core/tr808.*`; circuits from **8W8 by A Thousand Details - https://github.com/athousanddetails/schwung-8W8**, GPL-3.0 with additional terms, converted to single precision in `vendor-src/8w8`; see its README for provenance, terms and the differences from 8W8 as a kit). One machine per 808 instrument (BD, SD, LT/MT/HT, LC/MC/HC, RS, CL, MA, CP, CB, CH, OH, CY), in the picker under their sound or the 808 engine tab, pattern keys `tr808:808_*`. SOURCE carries TUNE, DEC and DRIV, DIST (seven 8W8 drive characters, DRIV 0 = dry), LEV, plus ATK/TONE on BD, SNAP on SD and ATK on MA; defaults are 8W8's reference settings. Velocity and TRIGGER note follow 8W8's mapping (see vendor README). There is no CH/OH choke, send FX or kit bus: those belong to the track/master FX here. At defaults and full velocity the voices peak between 0.26 (LC) and 1.07 (CB); extreme LEV/DRIV settings reach about 5. Desktop float-vs-original parity is in `tr808_upstream_test`; Seed callback load is unmeasured.
- All 59 machine candidates per track are preallocated for desktop assignment. Seed needs an actual memory/stack/flash budget and measured callback load.
- Seed flash storage has not been checked on hardware. Independent effects sequence lengths/rates, MIDI/USB audio and panel firmware remain unimplemented. Qualify the selected 44.1 kHz clock/WM8731 configuration on Seed before expanding DSP; desktop success is not hardware evidence.

FX/MOD/mixer controls, DSP calibration and limits: [page design](../docs/firmware/signal/fx-mod-mixer.md). On Linux, MDKIT also builds a headless `libmd_live.so` for offline Python regressions; set `MD_LIVE_LIBRARY` to override its path. AudioQueue playback remains macOS-only.

MD machine assignment (including initial tracks) loads the per-voice SOURCE defaults in
`md-defaults.json`, imported from MDKit revision `96157fe4fbda17bf4cae3168f52437d8232e6570`
(CC0-1.0). `tools/gen_emulator_catalog.py` validates coverage and generates the catalog
defaults. Unused controls and M2K voices retain 64. Saved pattern loads retain their stored values.
