# Instrument requirements

Intended behavior, including features still to build. Current implementation: [README](README.md). Open work: [task board](../TASKS.md). Keep unresolved behavior explicit before implementing it.

## Instrument and patterns

- A standalone instrument for live pattern/bank jamming: MD drum synthesis plus M2K GND, SID, FM, SWAV, DIGI-WAV and VOX synths. Duplicate M2K drum engines are excluded; samples come later. No song arrangement, chords, arpeggiator or scale system.
- Sixteen independent tracks; any machine may appear on any track, including duplicate instances with independent settings. One active voice per track; new hits or machine changes replace it, with machine-specific retrigger/reset behavior.
- Patterns own assignments, sounds and sequences; no shared kits. Complete-pattern JSON is intended. Explicit saves to onboard flash are selected; unsaved-edit retention, switching, reload/recovery rules and schema remain undecided.
- Stereo output and stereo USB audio/MIDI. USB recording level is independent of the physical master-volume knob; stream directions, format/rate and playback routing remain open.

## Sequencing and locks

- Independent 1–64-step track lengths/rates, including 2×, 0.5× and 0.25×; full rate set remains open. Per-step microtiming with quantization toward the grid.
- A master cycle queues pattern changes, including across banks; bank browsing alone does not change playback. Phase/reset and tail rules remain open.
- Locks override bases without overwriting them; unlocked hits restore base. Lock-only steps and temporary bypass of stored locks are required. Bypass names/scope and ringing-tail behavior remain open.
- Every parameter-page setting is intended to be lockable, including machine selection, trigger conditions, mixer and shared FX. Structural-setting boundaries and incompatible machine-lock handling need decisions.
- Percentage and loop conditions (e.g. 1:2, 4:4), retriggers and live hit/encoder recording are required. Combination/counting, quantization, overdub and overwrite rules remain open.
- Swing/slide/accent use Machinedrum as the intended reference; sequencing, retriggers, mixer/sends and master-cycle behavior use Digitone as reference. Review the relevant manual and confirm generation before treating details as agreed behavior.
- Momentary Fill with a custom looping algorithm across playing sounds; exact algorithm, condition interaction and performance gestures remain open.

## Panel behavior

RECORD toggles step editing independently of transport and lock bypass; its LED follows record state. Default trig buttons select tracks and show track hits. In RECORD they edit steps on the selected track. Leaving RECORD cancels pending step gestures.

A tap shorter than 0.5 seconds toggles a step; longer holds leave its trig unchanged. Held steps plus encoders edit locks. Disabling a trig clears source and trigger locks. Lock tiles invert; edited parameter labels show an inverted numeric value for two seconds, then return to names. SOURCE retains long potentiometer needles.

TRIGGER A–D are ROOT, VEL, LEN and COND; E–H are inactive. Both source and trigger settings have independent per-track bases and per-step locks. Note pitch and machine tuning remain separate. Current emulator units: MIDI note 0–127, velocity 0–127, length 1–127 units of 1/16 step, probability 0–100%. Length units are provisional; loop conditions are future work. A rejected probability hit changes no voice. One-shot drum tails survive gate release.

Current picker/mute gestures are documented once in [simulator controls](../simulator/README.md).

## Intended audio routing

```text
Trigger (note, velocity, gate, probability) + locks
  → Machine → Filter 1 → Filter 2 → Track drive → Amp
      ├─ dry ────────────────────────────────┐
      ├─ delay send → shared delay return ───┤
      └─ reverb send → shared reverb return ─┤
                         Stereo mixer → Master drive → Compressor → Output
```

The two filters are independent. Amp precedes sends so effect tails can continue after dry sound ends. Each track owns its send amounts and a separate mixer level. One pattern-specific FX sequence controls shared delay/reverb parameters; each master effect has its own sequence. These sequences follow the master cycle, may have independent lengths/rates, and contain parameter changes only, including multiple locks per step. Shared FX locks affect their entire bus.

Filter types/bypass, exact mixer/send behavior, additional master effects and tail/reset behavior remain open. Master drive then compressor is the current agreed order. Audition an audio-excited DaisySP Resonator against desired Hortator behavior before choosing placement, instances, excitation, tuning or dry/wet controls. Self-excited modal/string voices are separate machine options. Custom performance effects need an agreed first set, gestures, routing, release/reset rules and buffer limits; no whole Hortator application/performance-code port is selected.

Reference manuals: [Machinedrum](../reference/ELEKTRON_SPS1UWMKII_ENG.pdf), [Digitone II](../reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf).
