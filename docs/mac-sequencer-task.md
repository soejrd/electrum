# Mac sequencer: focused agent handoffs

> **26 October 2026:** Historical handoffs for the existing Mac/SuperCollider prototype. Preserve implemented behavior as a porting reference; current assignments and prerequisites live in [TASKS.md](../TASKS.md).

21 October 2026. The owner has listened to the Mac stress demo and reports that audio sounds fine. Pi capacity validation can proceed independently. Develop the sequencer natively on Mac against the existing SuperCollider plugin at 44.1 kHz.

Run **one task below per handoff**, then return to the owner. These are not instructions to execute the whole roadmap in one session. The controller simulator has a [separate plan](controller-simulator-plan.md).

## Task 1: make TRX-SD available

Copy this section to the agent first, unless TRX-SD has already been integrated and validated.

Your one task is to add the supplied TRX-SD voice to the existing SuperCollider plugin, preserving its reference DSP.

Read `firmware/README.md`, `firmware/voices.json`, `firmware/docs/integration.md`, `firmware/tests/README.md`, and the existing generator/build setup. Inspect current work before editing; preserve unrelated changes, including any Pi-validation work.

EFM-BD is already wrapped. TRX-SD is still listed under `blocked`, but `reference/out/trx-b2-sine.h` and `reference/out/trx-sd-data.h` are present locally. Verify dependencies instead of treating that stale inventory label as evidence that files are absent. The source is `reference/machines/trx/sd/md_trx_sd.c`; its controls are PTCH, DEC, BUMP, BENV, SNAP, TONE, TUNE, CLIP. Derive registration metadata from the source.

Add only TRX-SD through the existing inventory/generation/build process. Include it in native-versus-SuperCollider validation, including control changes and retriggers, and check that existing voices still pass. Record any required source-packaging changes; do not fabricate tables or import all remaining voices. Do not change the reference sound algorithms.

Deliver the playable TRX-SD UGen and concise evidence of validation. Update relevant inventory/docs. STOP and report what changed, what passed, and any blocker. Do not start the sequencer automatically.

## Task 2: two-track sequencer with parameter locks

Copy this section to the agent after Task 1 passes.

Your one task is a small, reusable two-track sequencer running natively on Mac: EFM-BD on track 1, TRX-SD on track 2, with a 16-step loop and parameter locks. This is the first slice of our actual instrument application, not a separate desktop product.

Read `software.md`, `docs/instrument.md`, `docs/signal-path.md`, this file, `docs/controller-simulator-plan.md`, and the plugin integration/validation docs. Verify both voices are available first. If TRX-SD is unavailable, report the prerequisite and stop; do not silently substitute EFM-SD.

### Scope and interface

- One in-memory pattern, two monophonic tracks, sixteen sixteenth-note steps per track, common adjustable tempo; default 120 BPM. Fixed machine per track for this task.
- Start, stop and restart from step 1. Clear pending events on stop so they cannot produce later hits. Define a bounded scheduling lookahead and document when edits become effective.
- Toggle trigs; edit track base parameters; set/remove per-step locks; enable/disable lock application without deleting locks. Support all eight machine controls through metadata; demonstrate at least pitch and decay locks.
- Keep pattern/base/lock data separate from audio nodes and the scheduler. Resolve a fresh effective parameter set from base plus the current step's overrides; never mutate base values to apply locks. Avoid hardcoding a two-track limit into that model.
- Expose small callable commands and state snapshots usable by a future panel adapter. Include transport state, current step, selected track, base values and lock information. A simple sclang command/demo interface is sufficient; do not build a browser UI in this task.
- Prefer existing SuperCollider scheduling facilities for this first slice. Keep musical time and timestamped audio dispatch outside any future browser UI. Do not add another framework merely for this demo.
- Use a repeatable kick/snare pattern, conservative output level, and clear launch/stop instructions. Reuse audio infrastructure where practical without refactoring the stress demo or building new effects features.

### Parameter-lock behavior to prove

Logical behavior: a step's effective values are its track base plus that step's locks; the following unlocked step resolves back to base. Restore parameters missing from the new lock set, not only parameters explicitly edited on that step. Locks on one track must never affect the other. Bypass uses current base values and preserves stored locks.

For this slice, propose restoring control targets at each step boundary, including empty steps. That can affect a ringing voice; explicitly label this as provisional because final tail/lock-only-step behavior remains unresolved. Do not claim the full Elektron semantics are settled.

Audio behavior needs special attention: the reference voices smooth/latch controls, and some trigger-time values can capture the previous setting. Do not assume that sending a control update and trigger together, or simply moving it 32 samples earlier, guarantees the locked hit gets the intended value. Inspect and measure EFM-BD and TRX-SD specifically. Scheduling lookahead alone does not make a parameter change execute earlier on the server.

Preserve the reference DSP. Measure the effect of the chosen control/trigger ordering at initial playback, alternating locked/unlocked hits, consecutive locks and loop wrap. Document lead time, smoothing and any effect on the preceding tail. Do not solve this by silently shifting musical hit times, overlapping voices or changing DSP behavior. If accurate per-hit locks need a new voice-control API or a product decision, stop with a minimal reproducer and a focused recommendation instead of burying the limitation.

### Acceptance

- A repeatable audible two-track loop with live tempo changes, trig edits and lock edits.
- Deterministic checks for base/lock merge, restoration, lock removal, bypass, track isolation, wraparound and stop/restart. Use a fake clock/event sink where suitable; tests should inspect observable behavior.
- An audio rendering comparison or equivalent measurement showing what locked versus base hits actually receive, including both voice families. Clearly separate logical lock correctness from audible parameter settling.
- Repeated start/stop leaves no stray scheduler routines or owned audio nodes. Own resources explicitly; do not stop unrelated SC sessions.
- A documented command/state boundary for the simulator; no sequencing logic hidden in an eventual frontend.

Excluded: browser/panel UI, Pico firmware, Pi deployment, persistence, banks, pattern switching, swing, microtiming, per-track rates/lengths, live recording, fill, machine-selection locks and FX automation. Keep those future requirements possible without implementing them now.

Update the relevant instructions, then STOP. Report what changed, what was actually tested, launch/stop commands, the demonstrated lock behavior and any unresolved issue. Let the owner listen and choose the next single task.
