# Instrument requirements

**USB requirement update, 30 October 2026:** stereo USB audio/MIDI is sufficient, replacing the previous sixteen-channel USB recording target. The sixteen internal instrument tracks remain. USB records the stereo mix; USB recording level remains independent of the physical master-volume knob. Exact USB format/rate and playback routing remain implementation work.

Working interview notes, started 20 October 2026. This document describes the desired instrument; the selected Seed Rev5/G0B1 implementation is documented in [software.md](../software.md). Requested features below are captured from the owner, with exact behavior still to be defined. Recommendations and unanswered questions are not decisions.

## Intended experience

A personal Elektron-inspired standalone instrument with a fully customizable display, sequencer behavior and performance workflow. Desktop simulation should make it possible to develop before the physical panel is ready.

Confirmed musical scope:

- Primarily a drum machine for live jamming, including switching patterns and banks. Song arrangement is outside the current scope.
- Initial sound generation is synthesis only, with approximately 30 drum synthesis machines. Sample playback is a future requirement.
- **12 November 2026:** add MONO2K synth machines alongside the MD drum voices, using the same sixteen tracks and freely assignable machine model. Target GND, SID, FM, SWAV, DIGI-WAV and VOX families; duplicate MONO2K/Hortator drum engines are not requested. Interested in Hortator-like resonators and custom performance effects; exact routing and performance gestures remain to be defined. This expands the sound palette beyond the original drum-only machine inventory.
- **13 November 2026:** the shared trigger stage carries note pitch, velocity, gate length and probability for drums and synths; it supplies the common event model for both.
- Trigger note and the machine's own tune/pitch control are separate ways to pitch a sound. Both support a base value and per-step overrides; triggering C4 produces a higher pitch than C3. Exact reference tuning/ranges remain to be defined. No chords.
- No arpeggiator, scales or extensive melodic playing features; other instruments cover those roles.

Confirmed track and pattern model:

- 16 independently sequenced tracks. Any machine can be assigned to any track, including multiple instances of the same machine with independent settings.
- Each machine defines what happens to an existing voice when another hit arrives on the same track. Cutting off the previous hit is expected for some machines, not imposed universally.
- Each pattern contains its own machine assignments, sound settings and sequence. Shared kits are not part of the agreed model.
- Owner envisions a JSON representation containing the complete pattern. File layout, schema and the boundary between pattern settings and device-wide preferences remain to be defined.

Confirmed audio model:

- Each track has one active voice; a new hit, including a machine-change p-lock, replaces the previous voice.
- Per-track processing has two filter stages, drive and amp level. Amp precedes the effect sends so effect tails can continue after the dry voice.
- Each track has separate send amounts to shared delay and reverb buses. Per-track send locks do not affect other tracks' send amounts.
- Shared FX parameters such as feedback can be p-locked and affect the shared bus. One pattern-specific FX settings sequence controls shared delay/reverb; each master effect has its own pattern-specific sequence. These effect sequences follow the pattern cycle, may have independent lengths/rates, contain parameter changes without sound triggers, and allow multiple locks on each step. Every effect parameter is step-controllable.
- Each track has a separate internal-mixer level. Master effects follow the stereo mixer; compressor and drive are initial examples.
- The two track filters are independent stages. Per-track drive and master drive are separate effect instances. The current master order is mixer → master drive → compressor → stereo output.
- More detail: [Signal path](signal-path.md).

## Confirmed sequencing behavior

- Independent track lengths, 1–64 steps, and track rates relative to the main tempo. Rates include 2×, 0.5× and 0.25×; the complete set remains open.
- Per-step microtiming, with quantization toward the grid.
- Parameter locks override a base value for that step only, without replacing the base value. Lock-only steps can change parameters without triggering a sound.
- Standard mode temporarily bypasses parameter locks while preserving the sequence and stored locks; extensive mode applies them. Exact mode names and how trigger-page overrides interact with bypass remain open.
- Every setting on a parameter page is intended to be p-lockable, including trigger probability, loop conditions and machine selection. Mixer/shared FX locking is accepted with Digitone as the behavioral reference. Exact shared-parameter ownership/conflict rules and the boundary around structural setup settings await clarification/manual review.
- Trigger conditions include percentage probability (e.g. 40%) and loop conditions (e.g. 1:2 and 4:4), following the owner's Digitakt/Digitone reference. Exact combination and counting rules remain open.
- Swing, slide and accent should follow the Machinedrum implementation. Details are deliberately deferred until a later manual review; the prior interview's suggested specifics are not accepted definitions.
- Holding Fill momentarily invokes a fill. A custom looping fill algorithm operating across playing sounds is envisioned; generated versus programmed fill behavior and interaction with conditions remain undecided. Do not assume Digitakt's complete fill implementation.
- A master pattern cycle provides a boundary independent of individual track lengths/rates, with Digitone as the reference. Selecting a pattern queues it for the cycle boundary, including across banks; browsing banks alone does not change playback. Exact track phase/reset rules remain open.
- Live recording of played hits and encoder movements is required. Detailed overdub, quantization and overwrite rules remain open.
- Per-step retriggers are required, with Digitone as the reference. Exact controls and ranges await manual review.

## Deferred behavior and next decisions

The first interview pass is sufficient to describe the instrument's direction, not a complete implementation specification. The MCU architecture is selected; the musical questions below remain open.

- **Manual review later:** use Machinedrum for swing/slide/accent, and Digitone for referenced sequencing, conditions, retriggers, master-cycle and page-locking behavior. Confirm which Digitone generation/manual applies before treating details as requirements. References are intentions, not verified feature equivalence.
- **Explicitly unresolved:** lock-bypass treatment of trigger parameters; behavior of locks on already-ringing voices; tails across pattern changes; custom fill algorithm; FX sequence trigger/timing model; master effect order; mixer/send behavior pending Digitone manual review.
- **Sound identity:** define the initial machine families, sonic goals and a representative first machine. Approximately 30 remains the initial target, not a completed machine specification.
- **Live state:** define explicit save, reload, temporary changes, and retention of unsaved edits when switching patterns and returning.
- **Performance interaction:** define the essential gestures and what the eight encoders control during a jam, including the meaning of the drive page.

## Requested features

| Area | Starting requirements | Details to resolve |
| --- | --- | --- |
| Sequencer | 16 tracks; independent lengths up to 64 steps and tempo multipliers; microtiming; adjustable tempo; swing | Complete rate set, step resolution, clock synchronization |
| Organization | Patterns and banks; saving and reloading | Projects, sounds/kits, ownership of settings, live versus saved state |
| Step expression | Machinedrum-inspired swing, slide and accent controls; parameter locks | Which parameters, placement, interpolation, interaction with base values |
| Modes | Standard/extensive mode temporarily bypasses/applies stored locks | Exact names, scope of bypass for trigger-page parameters |
| Parameter pages | Trigger, quantize, source, machines, filter, effects, modulation, mixer | Page contents, track/global scope, navigation |
| Setup | Drive page; FX settings/setup; page setup for step count and rate | Meaning of “drive”; distinction between screen pages and sequencer pages |
| Panel interaction | Eight encoders controlling the display; fill button | Parameter mapping, held-step editing, fill behavior |
| Performance | Performance controls | Gestures, macros, temporary changes, return to saved state |

## Decision tree

Work through these branches as their prerequisites become clear:

1. **Purpose:** musical role, sound sources, playing context.
2. **Tracks and voices:** track count, machine choices, polyphony, routing.
3. **Sequencing:** steps, timing, trigs, locks, swing, slide, accent, fill.
4. **State:** patterns/banks/projects, sounds/kits, save/reload and recovery.
5. **Interaction:** screens, encoders, shortcuts and performance gestures.
6. **Implementation fit:** evaluate existing foundations against the agreed behavior.

The tree can change as answers reveal dependencies. Define glossary terms when their meaning is agreed; record ADRs only for consequential design trade-offs.

## Interview record

### Round 1 — settled

- Role: drum machine with basic pitched playback, not a general melodic sequencer.
- Sources: approximately 30 synthesis machines initially; samples later.
- Workflow: live pattern/bank performance, not song arrangement.

### Round 2 — settled

- 16 tracks; freely assignable and duplicable machines.
- Same-track retrigger behavior belongs to the machine definition.
- Patterns own their machine assignments, sound settings and sequences; JSON is the intended representation.

### Round 3 — answered, with explicit deferrals

- Independent lengths/rates and microtiming accepted.
- Trigger note and machine tuning both support base/per-step values; no chords.
- Step-only locks, lock-only steps and temporary lock bypass accepted.
- Machinedrum swing/slide/accent details deferred to manual review.
- Momentary fill accepted; custom fill algorithm deferred.
- Percentage and loop conditions accepted; all page parameters intended to be lockable.

### Round 4 — answered, with explicit deferrals

- Machine-selection locks accepted; mixer/shared FX locks accepted with Digitone as reference.
- Exact standard-mode bypass scope deferred.
- Parameter changes on ringing sounds remain uncertain; owner asked whether this is legato or should be configurable. No decision made.
- Independent master pattern cycle and queued pattern changes accepted.
- Tails across pattern changes deferred.
- Live recording of hits/encoder movements accepted; retriggers accepted with Digitone as reference.

## Related notes

- [Software research](../software.md)
- [Hardware](../hardware.md)
- [Signal path](signal-path.md)
- Reference manuals: [Machinedrum SPS-1UW MKII](../reference/ELEKTRON_SPS1UWMKII_ENG.pdf), [Digitone II](../reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf)

## Confirmed panel modes (21 October 2026)

RECORD is a toggle, independent of transport and lock bypass. Its LED is on while record mode is active. In record mode, the sixteen buttons address steps on the selected track; they edit trigs and support held-step parameter locks. Pressing RECORD again returns to default view and cancels pending step gestures. In default view, the sixteen buttons represent tracks (button 1 = track 1, etc.); their LEDs light when those tracks are triggered. Step editing and parameter locking are unavailable in this view. The current simulator exposes only its two implemented tracks.

SOURCE display controls retain long potentiometer needles. Changing a parameter temporarily replaces its name with an inverted numeric value; it returns to its normal name two seconds after the last change.

In record mode, only a tap shorter than 0.5 seconds toggles a step; holding for 0.5 seconds or longer must leave its trig unchanged on release, even if no parameter was edited. Disabling a step immediately clears all its stored parameter locks. Re-enabling therefore starts with no locks. Active parameter locks invert the SOURCE knob tile rather than displaying a separate mark; the temporary edited-value label remains independent.

## Trigger page — confirmed 13 November 2026

Top row A–D: ROOT (note pitch), VEL (velocity), LEN (gate length), COND (probability). E–H remain empty/inactive. All four have per-track base values and independent per-step locks; removing a trig clears both trigger and synth locks. COND is 0–100% only; ratio/loop conditions are deferred. Emulator units: ROOT is MIDI note 0–127 (one semitone per detent), VEL 0–127, LEN 1–127 units of 1/16 sequencer step (16 = one full step), COND 0–100 in one-percent increments. LEN units are an initial implementation choice, not a hardware timing measurement. Locks resolve for each hit without overwriting base; an unlocked hit restores base. Chance failure suppresses the hit and its voice changes. One-shot drums keep their natural tails after gate release.
