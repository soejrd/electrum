# SuperCollider integration notes

How the supplied C drum voices are wrapped as SuperCollider UGens, and what the
wrapper does and does not change. Project layout and build steps are in
[../README.md](../README.md); voice availability is in
[dependency-audit.md](dependency-audit.md).

## What is wrapped

One UGen class per buildable voice, named exactly like the C UGen
(`MD_EFM_BD`, `MD_EFM_CB`, ...). Each class is defined in
[../sc/generated/MDVoices.sc](../sc/generated/MDVoices.sc), generated from
[../voices.json](../voices.json). The DSP is the reference C; nothing was
translated, reordered or optimised.

```
in 0            = trigger gate (fires on a non-positive to positive crossing)
in 1..N         = controls, stock knob order, 0..127, centre 64
in N+1..2N      = optional per-hit lock values (0..127, -1 = no latch)
out 0           = mono audio at 44.1 kHz
```

## Per-hit locks versus ordinary controls

Inputs 1..N are ordinary knobs: they go through the voice's measured
smooth/latch clock and are unchanged. The optional inputs after them are
per-hit lock values. They are read at the trigger edge and written straight
into the voice's control clock for that hit
(`md_voice_instance_latch_controls`), so a lock is exact on its own sample and
never arrives early for a neighbouring hit. Controls the previous hit latched
but the current one does not are restored to the ordinary value at the
trigger. Voices without those inputs, or with `-1` in them, behave exactly as
before.

## Instance state

Each UGen owns exactly one `md_voice` instance. `RTAlloc` provides the block and
`firmware/src/md_voice_instance.c` aligns the voice state to 64 bytes inside it,
so:

- no two instances share a cache line, and
- the ABI's "aligned to at least `sizeof(double)`" requirement is met even if
  the allocator hands back a coarser block.

The constructor runs the voice's `init`, so a new instance starts silent with
all controls at 64. The destructor returns the block to `RTFree`. There is no
allocation, file I/O, locking or general-purpose allocation anywhere in the
render path.

## Sample rate

`md_voice.h` defines the voices at 44100 Hz and the internal coefficients assume
it. The UGen checks `SAMPLERATE` at construction:

- 44100 Hz: normal operation.
- anything else: the instance prints one diagnostic to the SuperCollider
  console, outputs silence, and ends. It never re-pitches or re-times the voice.

This is deliberate. Resampling or per-rate coefficient work would be a separate
change with its own validation; silently detuning the instrument is worse than
failing.

## Block length and control cadence

Render length is passed straight to the voice, so any server block size works. A
512-frame block and 37-frame chunking of the same input produce byte-identical
output (verified; see the validation section).

Controls are **not** pushed to the voice every sample. The voices advance a
smoothed, latched 14-bit control clock in their own 32-sample blocks: a new
target relaxes toward it once per 12 blocks (384 samples), and the converted
coefficient is used from the following block. The UGen samples its control
inputs on those same 32-sample boundaries so that cadence is preserved. That is
why a knob move glides and latches, rather than jumping.

Consequence for parameter locks: a lock is a target change, not an immediate
value change. A one-step lock whose step is shorter than about 384 samples may
not be fully realised before the next change arrives. The stock instrument
behaves the same way; this is preserved rather than "fixed".

## Triggers

A trigger is raised on a non-positive to positive crossing of input 0. The
stream is split at that exact sample, then the voice is called.

- EFM voices apply the trigger immediately: the hit starts on the crossing
  sample.
- TRX and PI voices queue it until their next 32-sample boundary, matching the
  reference: the hit is quantised to that boundary, exactly as on hardware.

Trigger and control change in the same block: the trigger is raised first, in
order of sample position, and the voice then reads whatever control value its
clock last published. Voices that latch a value at trigger time (for example
TRX-OH/Metal gain, TRX-BD ramp) capture the pre-change value if the change is
sampled into the same boundary after the trigger, which is what the reference
does. If a sequencer needs "lock applies to the hit it triggers", the lock must
be sent at least one control boundary (32 samples) ahead of the trigger; this is
an intentional property of the voices, not a wrapper parameter.

## Live graph and bus ordering

[../examples/04_stress.scd](../examples/04_stress.scd) is the live version of the
capacity experiment: one synth per track (voice -> two filters -> drive -> pan),
shared delay and reverb buses, and a master synth with drive and compression.

Two ordering rules matter on `scsynth`, and getting either wrong leaves the graph
silent while all the nodes still appear to be running:

- **A reader must run after every writer of a bus in the same block.** The
  master reads the dry and send buses, so it must execute *after* the tracks.
  The script adds tracks with `addToHead` and the master with `addToTail`;
  adding the master to the head makes it read a bus that has not been written
  yet this block, which sounds like silence, not an error.
- **`Bus.audio(srv, n)` returns a Bus; synth arguments need `bus.index`.** Passing
  a Bus object through an array of synth args serialises as a string and the
  server rejects `/s_new` with "wrong argument type".

`Synth` also takes a **name or symbol**, not a `SynthDef` object, and it defaults
to `Server.default` — a dedicated `Server(...)` instance needs
`Server.default = srv` (or an explicit target) before `Synth`/`Bus` calls reach
it. The launch script runs its own `sclang`, so reassigning the default server
there does not affect a SuperCollider IDE.

## Validation

Two independent paths render the same voices:

- `md_render` (native C, no SuperCollider) drives voices only through
  `md_voice_instance`, the same code the UGen uses.
- The UGen drives them inside `scsynth`.

Because both share the adapter, a matched scenario should agree sample for
sample. The comparison and the stress run are described in
[../README.md](../README.md#validation); what has and has not been executed is
recorded in [../../software.md](../../software.md).

## Files

| Path | Role |
| --- | --- |
| `src/md_voice_instance.[ch]` | host-agnostic per-instance wrapper, no SC dependency |
| `src/md_voice_ugen.cpp` | the UGen: rate guard, control sampling, trigger edges, RT memory |
| `src/md_voice_registry.[ch]` | generated table of buildable voices |
| `src/md_voice_voices.inc` | generated per-voice ctor/load boilerplate |
| `sc/generated/MDVoices.sc` | generated UGen classes |
| `sc/MDVoices.sc`, `sc/MDTrigger.sc` | hand-written helpers |
| `tools/gen_sc_classes.py` | regenerates all of the above from `voices.json` |
| `tools/md_dependency_audit.py` | regenerates `dependency-audit.*` |
| `tools/md_render.c` | native renderer used for comparisons |
| `tools/md_bench.c` | capacity/stress harness |
