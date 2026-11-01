# Two-track sequencer (first slice)

> **26 October 2026:** this describes the existing SuperCollider reference. Production sequencing/application behavior must be ported to H743; G0B1 owns the panel. See [current software plan](../../software.md).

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
| `firmware/tests/md_lock_test.c` | exact per-hit latch/restore engine-state checks |
| `firmware/tests/sequencer_latch_check.py` | native vs scsynth latch path, pitch and decay |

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

## Lock dispatch: per-hit latch

A lock belongs to the triggered hit on its own step and to nothing else. That
is implemented as an explicit latch path, separate from ordinary knob
smoothing:

- The sequencer sends each track's **base** values through the ordinary
  control inputs, and only the current step's locks through extra
  `lock<control>` inputs.
- At the trigger sample the UGen calls
  `md_voice_instance_latch_controls(state, mask, values, base)`, which writes
  the locked controls straight into the voice's own `md_control_clock`
  (`target`, `raw`, `current`, `pending`), so that hit reads them exactly with
  no glide and no lead time.
- The adapter remembers which controls the previous hit latched. Controls
  latched by that hit but not by this one are restored to **base** at the
  trigger, so an unlocked hit after a locked one uses base settings exactly.
- Every other control is untouched, so ordinary knob moves keep the measured
  smooth/latch clock (`raw <- (3*raw+target)/4` per 384 samples). Smoothing is
  not disabled globally.
- There is still one voice per track; hit timing never moves.

What that gives, per requirement:

| Requirement | Behavior |
| --- | --- |
| lock belongs to its hit | latched at that hit's trigger, delivered on the same sample |
| does not alter the preceding hit | base stays in the ordinary path; a later lock cannot reach an earlier hit |
| preserves base values | locks never write the base inputs or the track's stored base |
| following unlocked hit uses base | exact restore at the trigger, not a 384-sample glide |
| consecutive locks | each hit latches its own values; no stale carry-over |
| first hit and loop wrap | same path; no special case |

The latch is reachable from SuperCollider as the generated classes' `lock*`
keyword inputs (`-1` = no latch), and natively as `--latch INDEX:VALUE@FRAME`
in `md_render` plus `md_voice_instance_latch_controls()`.

### Tail behavior (provisional)

A latch updates the voice's control **target** as well, so a ring after a
locked hit continues from the locked value until the next hit restores base.
That is a deliberate consequence of "the lock belongs to its hit", but the
final rule for tails, lock-only steps and overlapping decay is still
unresolved in [instrument requirements](../../docs/instrument.md). This slice
does not implement lock-only steps.

### Evidence

No claim here is inferred from pattern data alone.

- `firmware/tests/md_lock_test.c` reads the voice's own control clock at every
  trigger sample. It covers pitch and decay, both voices, alternating
  locked/unlocked hits, consecutive locks, the first hit, loop wrap across two
  cycles, and step lengths for 120/90/160 BPM: **97 checks, all pass**.
- `firmware/tests/sequencer_latch_check.py` drives the same sequences through
  `scsynth` (UGen `lock*` inputs -> adapter -> voice clock) and through
  `md_render` (same adapter API). All 12 voice/control/tempo combinations are
  **sample-identical (max error 0)**, and every locked hit differs audibly
  from the same hit without its lock.
- `firmware/tests/sequencer_test.scd` (44 checks) covers the model side: which
  lock each event carries, bypass, track isolation, wraparound, stop/restart.

On the server the control-rate `/n_set` applies on a 64-sample block, so the
audible lock lands on the block boundary containing the trigger. The native
path is sample-exact at the trigger frame. That one-block quantisation is the
normal scsynth control-rate limit, not a lock-specific workaround.

## Scheduling lookahead

`MDSequencerDriver` uses `TempoClock.schedAbs` and returns the step interval as
the reschedule delta, so each boundary is scheduled one step ahead of itself
(about 5512 samples at 120 BPM) — a bounded one-step lookahead. The sequencer
no longer dispatches controls early: the latch applies at the boundary. Edits made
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
`MDSynthSink` gates on the server (`NamedControl.tr` + `Trig1`) and sends lock values
only on triggering steps, so no per-hit language timer can outlive a stop.
Nothing touches other servers or Synths.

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

## Startup and master output correction

The previous counter/Changed gate could swallow a trigger arriving in the
node-creation block. The production SynthDefs now use an explicit trigger
control, and each track receives base values, locks and its trigger in one
OSC message. No warm-up bar is required. Snapshots expose `playhead = -1`
until the first boundary is dispatched, then 0 for step 1; `step` still denotes
the next boundary. This prevents a startup display wrap to step 16.

The sequencer/simulator master is now linear gain only: no compressor,
`tanh` saturation or hard clipping. Track gain is unchanged. The separate
capacity stress demo deliberately retains its effects workload.

`python3 firmware/tests/startup_check.py` renders the actual production
SynthDefs offline and checks first-hit locks at startup and linear master gain.
Restart the simulator process to load the updated classes and SynthDefs;
refreshing the browser alone cannot update the running audio application.
