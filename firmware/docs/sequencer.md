# Two-track sequencer (first slice)

One in-memory pattern, two monophonic tracks, sixteen sixteenth-note steps,
one tempo. This is the first slice of the instrument application, not a desktop
product: the pattern model, transport and command surface are the reusable
parts, and the demo is a thin driver over them.

- Track 1: EFM-BD (machine 32), kick on the quarters.
- Track 2: TRX-SD (machine 17), snare on 2 and 4.
- Default tempo 120 BPM. Both voices are 44.1 kHz-only.

Code:

| File | Role |
| --- | --- |
| `firmware/sc/MDSequencer.sc` | `MDPatternStep`, `MDPatternTrack`, `MDPattern` (data + resolution), `MDSequencer` (transport + step -> event block), `MDNullSink`, `MDRecordingSink`, `MDSynthSink`, `MDSequencerDriver` (the clock) |
| `firmware/sc/MDTwoTrack.sc` | the two-track application: SynthDefs, resource ownership, command surface |
| `firmware/examples/05_two_track.scd` | runnable demo |
| `firmware/scripts/md_sequence.sh` | launches a private scsynth and sclang |
| `firmware/scripts/md_sequence_stop.sh` | stops them |
| `firmware/tests/sequencer_test.scd` | deterministic model checks |
| `firmware/tests/sequencer_live_test.scd` | live transport/resource checks |
| `firmware/tests/sequencer_audio_check.py` | what a locked vs base hit receives |

## Layers

The pattern data, the lock resolution, the transport and the audio are separate:

- `MDPattern`/`MDPatternTrack` hold the machine, control names, base values and
  steps, and resolve a step's effective values. They know nothing about audio,
  time or the server. There is no two-track limit in the model; the demo adds
  two tracks to one pattern.
- `MDSequencer` owns transport state and turns one boundary into a list of
  per-track events `(track, step, trig, sounding, target, lockEnabled)`.
- A sink decides what an event becomes: `MDRecordingSink` records it,
  `MDSynthSink` sends it to Synth nodes, `MDNullSink` drops it.
- `MDSequencerDriver` owns the only `TempoClock` and ticks the sequencer.

A future panel adapter needs only the command methods (`toggleTrig`,
`setBase`, `setLock`, `removeLock`, `setLockEnabled`, `selectTrack`,
`setTempo`) and `snapshot`. No sequencing logic belongs in a frontend.

## Lock semantics (logical)

- A step's effective values are its track base plus that step's locks.
- Every control the step does not lock resolves to base, so an unlocked step
  restores all controls, including empty steps.
- Applying a lock never mutates base values.
- Locks are per track. A lock on track 1 cannot reach track 2.
- `setLockEnabled(false)` bypasses locks and keeps them stored; re-enabling
  restores them.
- Stop clears the transport and pending values. A boundary while stopped emits
  nothing, and restart re-primes step 0.

Restoring targets at every step boundary — including empty steps — is
**provisional**. It can retarget a ringing voice, and final tail/lock-only-step
behavior is not settled (see [instrument requirements](../../docs/instrument.md)).
This slice does not implement lock-only steps, tails across pattern changes, or
per-hit lock scoping; it only makes the boundary behavior explicit.

## Lock dispatch and audible settling

A lock is a control *target* change, and the reference voices smooth it:
`raw <- (3*raw + target)/4` once per 12 DSP blocks (384 samples), with the
converted coefficient used from the following block. A target sent at the
triggering sample therefore does **not** reach the hit it is attached to; it
reaches a later hit.

`MDSequencer` resolves effective values exactly and then targets them
`leadSteps` ahead of the hit:

- `leadSteps = 1` (default): the control target is sent one step (5512 samples
  at 120 BPM) before the hit it belongs to, so that hit sees the settled value.
- `leadSteps = 0`: the target is sent at the hit boundary, which shows the
  limitation — the hit receives the pre-change value.

Hit times never move; only the control-target time moves. Nothing overlaps
voices and nothing changes the reference DSP.

### Measured settling

Measured with `firmware/tests/sequencer_audio_check.py`, which drives both
`md_render` and `scsynth`. Decay energy is monotone in DEC for both machines, so
the reported fraction is `(E_hit - E_base) / (E_lock - E_base)`: 0 means the hit
received the pre-change value, 1 means the settled locked value.

| Voice | DEC | lead 0 | 1 step (5512) |
| --- | --- | --- | --- |
| EFM-BD | 92 → 30 | 0.59 (native) / 0.42 (scsynth) | 0.99 / 0.99 |
| TRX-SD | 64 → 30 | 0.32 (native) / 0.31 (scsynth) | 1.00 / 1.00 |

The native sweep also shows the settling curve: EFM-BD reaches 0.85 at 1536
samples and 0.96 at 3072; TRX-SD reaches 0.79 at 1536 and 0.94 at 3072. One
step is comfortably enough at 120 BPM; a faster tempo or a shorter step would
need a smaller lead or an explicit per-hit voice-control API.

PTCH is not measured by that feature: EFM-BD's oscillator is chaotic across
control histories and TRX-SD's PTCH barely moves energy, so raw-sample or energy
comparison there is not a reliable identifier. The DEC measurement establishes
the settling behavior; the same clock governs every control.

**Limitation and recommendation.** A one-step lead is not a full parameter-lock
model. It means a lock takes effect one step early for anything that reads the
target on a ringing tail, and a lock cannot distinguish "apply to this hit" from
"retune now". Truly per-hit lock accuracy needs either a voice-control API that
latches a target at the trigger boundary, or a product decision that controls
settle over a step and locks are pre-armed. Until then, the sequencer documents
the lead, keeps it configurable, and the DSP is untouched.

## Scheduling lookahead

`MDSequencerDriver` uses `TempoClock.schedAbs` and returns the step interval as
the reschedule delta, so each boundary is scheduled one step ahead of itself
(about 5512 samples at 120 BPM) — a bounded one-step lookahead. Edits made
through the command surface are effective at the next boundary; they do not
rewrite an already-scheduled boundary. Tempo changes apply from the next
boundary because beats are musical and the delta follows `beatsPerStep`.

## Controls

Controls are exposed in stock knob order from `firmware/voices.json`, all eight
per machine:

- EFM-BD: `PTCH DEC RAMP RDEC MOD MFRQ MDEC MFB`
- TRX-SD: `PTCH DEC BUMP BENV SNAP TONE TUNE CLIP`

Filters, drive, sends and master effects are out of scope for this slice.

## Resources

`MDTwoTrack.start` creates a private stereo voice bus, one Synth per track and
one master Synth at the tail, then starts the driver. `stop` stops the driver,
frees the owned Synths and the bus, nils the handles, and leaves nothing that
can fire later. `MDSequencerDriver.stop` clears its scheduled routine.
`MDSynthSink` gates on the server (`Changed` + `Trig1`), so no per-hit language
timer can outlive a stop. Nothing touches other servers or Synths.

## Run

```
firmware/scripts/md_sequence.sh                 # 120 BPM, live audio
MD_TEMPO=96 firmware/scripts/md_sequence.sh     # different tempo
MD_RECORD=1 firmware/scripts/md_sequence.sh     # 8 s to ~/md_two_track.wav
firmware/scripts/md_sequence_stop.sh            # stop (or Ctrl-C)
```

The script starts its own scsynth on `MD_PORT` (default 57131) at 44100 Hz, so
an open SuperCollider IDE is untouched.

## Not in this slice

Browser/panel UI, Pico firmware, Pi deployment, persistence, banks, pattern
switching, swing, microtiming, per-track rates/lengths, live recording, fill,
machine-selection locks and FX automation. The model keeps room for these
(per-track length, arbitrary track count, `MDPattern` as data) without
implementing them.
