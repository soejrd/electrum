Historical reference; relative paths describe the original directory. Current development instructions are in the owning subtree README.

# MD voice UGens (SuperCollider plugin)

> **13 November 2026:** Current production target is Daisy Seed Rev5 / STM32H750 + G0B1RCT6; see [software direction](../software.md). This directory implements the desktop/Pi SuperCollider reference, portable C voices and the M01 offline core below, not a complete STM32 firmware build. Keep these build/run instructions for that working reference.

Wraps the supplied C drum voices from [`../reference/machines/`](../reference/machines/)
as a compiled SuperCollider UGen plugin. The DSP is used as-is: no translation
to Faust/Rust, no re-derivation, no optimisation. The reference tree is left
untouched and the same C also builds into a SuperCollider-free native renderer.

Design and behavior details: [docs/integration.md](docs/integration.md).
Voice availability: [docs/dependency-audit.md](docs/dependency-audit.md).
Pi measurement procedure: [docs/pi-measurement.md](../docs/archive/pi-prototype/pi-measurement.md).

## Layout

```
firmware/
  CMakeLists.txt          build for the plugin, the native renderer and the bench
  voices.json             voice inventory: buildable + blocked, with reasons
  src/
    md_voice_instance.[ch]  per-instance wrapper; no SuperCollider dependency
    md_voice_ugen.cpp       the UGen (rate guard, RT memory, trigger edges)
    md_voice_registry.[ch]  generated: buildable voices
    md_voice_voices.inc     generated: per-voice ctor/load
  sc/
    generated/MDVoices.sc   generated: one class per buildable voice
    MDVoices.sc             hand-written inventory helpers
    MDTrigger.sc            gate helpers for trigger inputs
  tools/
    gen_sc_classes.py       regenerate everything generated from voices.json
    md_dependency_audit.py  regenerate the dependency report
    md_render.c             native renderer (direct C, no SuperCollider)
    md_bench.c              capacity/stress harness (no SuperCollider)
  tests/                    SynthDef generation and the comparison runner
  examples/                 runnable SuperCollider scripts
  scripts/                  macOS launch/stop scripts for the live stress demo
  vendor/supercollider/     SuperCollider source, for the plugin headers only
```

## Portable core (M01)

Build the self-contained offline slice with CMake and C99/C++17; no SuperCollider, audio-device library, private tables or network fetch is needed:

```sh
cmake -S firmware -B firmware/build/m01 -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=EFM_BD -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build/m01 -j 4
ctest --test-dir firmware/build/m01 --output-on-failure
./firmware/build/m01/md_core_render --output firmware/build/m01/md-core.wav --chunk 37
```

The WAV is two seconds of EFM-BD at 44.1 kHz, stereo PCM16 (same mono signal on both channels), with a SOURCE pitch lock on the second hit and restoration on the third. Offline monitoring gain is 0.25; this is not the full instrument mixer. `--chunk 512` produces the identical WAV. Existing `md_render` and `md_bench` also build with this EFM-only registry. Keep the default `ALL` set to build the original reference/plugin; it still needs SC headers and TRX-SD's private tables. `MD_BUILD_SC_PLUGIN=OFF` also works with `ALL` when those tables are available.

- `src/core/engine.*`: sample-timed one-machine host-independent renderer; 128-event fixed queue, same-frame insertion order, late/out-of-order/overflow rejection, source base/locks, deterministic probability and note gate release. Events at the end of a callback belong to the next callback. All enqueue/render operations require the same owner; this queue is not a thread-safe browser/IPC transport. All event frames and gate durations are resolved samples, not a pattern serialization format. No tempo clock or pattern sequencer yet.
- `src/core/efm_bd.*`: existing C drum wrapper with caller-owned aligned memory. Note pitch, velocity, gate duration and probability share the trigger contract. This first adapter accepts neutral MIDI note 60 only; transposition requests fail explicitly. SOURCE PTCH remains available. Velocity uses a linear monitoring law; note-off does not truncate the one-shot tail. Final trigger-pitch reference, velocity law and expressive synth gates are later adapter work.
- `tools/md_core_render.cpp`: allocating/file-writing offline host. Core processing uses preallocated storage and no OS/network/file APIs. Keep storage writes, UI transport and allocation on host/control paths.
- `tests/md_core_test.cpp`: byte-identical direct-C voice comparison (locks/restoration at off-block frames), seven callback sizes, trigger metadata/gate timing and replacement, deterministic probability, capacity/order/late rejection, queue wraparound, reset and independent instances. An accepting test machine exercises arbitrary note events; that does not claim EFM-BD transposition support.

13 November checks on this Mac: minimal tests pass; isolated source build with no SC vendor/headers or `reference/out` passes; default full build including SC plugin and existing `md_lock_test` passes; AddressSanitizer/UndefinedBehaviorSanitizer core checks pass; generator output is reproducible. One existing signed-comparison warning remains in `md_voice_ugen.cpp`. No live browser/audio-device or Seed validation is implied. Next card: E01 native audio host + existing browser panel, followed by MONO2K extraction as planned.

## Prerequisites

- CMake 3.16+ and a C99/C++17 toolchain.
- SuperCollider's `plugin_interface` headers. Either clone SuperCollider into
  `firmware/vendor/supercollider`, or point the build at an existing tree:

  ```
  cmake -S firmware -B firmware/build -DSC_SOURCE_DIR=/path/to/supercollider
  ```

  `SC_INCLUDE_DIR` can also be set directly if the headers are already
  unpacked somewhere (a directory containing `plugin_interface/SC_PlugIn.h`).

SuperCollider itself is not needed to build the plugin, and not needed at all
for `md_render`/`md_bench`.

## Build

```
cmake -S firmware -B firmware/build -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build -j
```

Outputs:

- `firmware/build/libMDVoices.scx` (`.so` on Linux) - the plugin.
- `firmware/build/md_render` - native renderer.
- `firmware/build/md_bench` - capacity harness.

## Install

Copy the plugin and the class files where SuperCollider will find them:

```
# plugin
mkdir -p ~/.local/share/SuperCollider/Extensions
cp firmware/build/libMDVoices.scx ~/.local/share/SuperCollider/Extensions/

# classes
cp firmware/sc/generated/MDVoices.sc firmware/sc/MDVoices.sc \
   firmware/sc/MDTrigger.sc ~/.local/share/SuperCollider/Extensions/
```

Or `cmake --install firmware/build` for the plugin alone. On the Pi, follow the
SuperCollider Raspberry Pi build notes and start `scsynth` at **44100 Hz**; the
plugin refuses other rates on purpose.

To run without installing, add `firmware/sc` to the language startup include paths and supply the built plugin directory to the server. See [validation instructions](tests/README.md).

## Use

```
// needs the plugin on SC_PLUGIN_PATH and the class files loaded
(
{
    var trig = Impulse.ar(MouseX.kr(1, 20));
    MD_EFM_BD.ar(trig, ptch: 64, dec: 80)
}.play;
)
```

Every generated class takes the trigger first, then its controls as keyword
arguments in stock knob order, 0..127, defaulting to 64. `MDVoices.buildable`
lists what exists; `MDVoices.classFor(\EFM_BD)` returns the class.

`MDTrigger.gate` turns an impulse or a held gate into a clean voice trigger;
`MDTrigger.gateAt` adds a sample offset for microtiming.

## Validation

Runnable checks, in order of cost:

```
# 1. the native renderer can list and render every wrapped voice
./firmware/build/md_render --list
./firmware/build/md_render --voice EFM_BD --frames 8192 --chunk 512 --trigger 0 --raw /tmp/a.raw

# 2. chunk-size independence: same input, different host block sizes
./firmware/build/md_render --voice EFM_BD --frames 8192 --chunk 37 --trigger 0 --raw /tmp/b.raw
cmp /tmp/a.raw /tmp/b.raw      # must be identical

# 3. scenario scripts: dense updates, retriggers, replacement
./firmware/build/md_render --voice TRX_OH --script tests/scenarios/dense.txt --raw /tmp/c.raw

# 4. capacity/stress (desktop figures are NOT Pi figures)
./firmware/build/md_bench --voices 16 --block 64 --seconds 30
./firmware/build/md_bench --voices 20 --block 64 --seconds 30

# 5. live stress graph on the Mac's own audio output at 44.1 kHz
firmware/scripts/md_stress.sh                 # 16 tracks
MD_TRACKS=20 firmware/scripts/md_stress.sh    # 20-track stress case
firmware/scripts/md_stop.sh                   # stop (or Ctrl-C in the launcher)
```

The SuperCollider-side comparison - render the same scenario through the UGen in
`scsynth` and diff against `md_render` - is written up in
[tests/README.md](tests/README.md), together with the live run that was executed
on this Mac. Nothing there is a Pi measurement.

## Regenerating

After editing `voices.json`:

```
python3 firmware/tools/gen_sc_classes.py
```

This rewrites `src/md_voice_registry.[ch]`, `src/md_voice_voices.inc` and
`sc/generated/`. Do not edit those by hand. The dependency report is regenerated
with:

```
python3 firmware/tools/md_dependency_audit.py
```

## Licensing and provenance

The voice sources under `reference/machines/` are SPDX `MIT`. The generated and
hand-written files in this directory are `MIT` as well, except
`vendor/supercollider/`, which is SuperCollider's own GPL-licensed source,
vendored only for its plugin interface headers; it is not part of the plugin
binary's sources and not modified. Keep the SPDX headers and the
`reference/out` provenance comments intact.

## Not built here

Sequencer, pattern model, display and panel firmware are out of scope for this
task. Nineteen voices remain blocked on private tables under `reference/out`
that are absent locally; see [docs/dependency-audit.md](docs/dependency-audit.md).

TRX-SD is wrapped, but unlike the EFM set/PI-MA/TRX-CH it does not compile
without `reference/out`: it includes the untracked `trx-b2-sine.h` and
`trx-sd-data.h`. Packaging the plugin therefore requires those two generated
tables to be supplied (see the packaging note in
[docs/dependency-audit.md](docs/dependency-audit.md)).
