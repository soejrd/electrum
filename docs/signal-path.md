# Signal path

Working design note, started 20 October 2026. The path below is the owner's initial proposal, not a settled specification. The instrument is a 16-track synthesized drum machine; see [instrument requirements](instrument.md).

## Current signal-path model

```text
Trigger (pitch, velocity, gate length, probability) + p-locks
    ↓
Machine (one active voice per track; machine change replaces that voice)
    ↓
Filter 1 → Filter 2 → Drive → Amp level
    ├── dry ───────────────────────────────────────────────┐
    ├── delay send → shared delay bus → delay return ──────┤
    └── reverb send → shared reverb bus → reverb return ───┤
                                                           ↓
                                             Internal stereo mixer
                                                           ↓
                                   Master drive → compressor
                                                           ↓
                                                    Stereo output
```

The trigger is a control event that starts or changes a voice, rather than an audio-processing stage. **Confirmed 13 November 2026:** the trigger page/event owns note pitch, velocity, gate length and probability for both drum and synth machines. These belong to the existing trigger stage, not a separate musical workflow. Probability decides whether a hit is dispatched; the dispatched note and gate feed the chosen machine. Gate release must not stop an inherently one-shot drum tail. Machine-specific pitch/velocity/release mappings remain adapter behavior to implement and validate. Each track has only one active voice: a new hit, including a machine change selected by a p-lock, replaces the previous voice rather than overlapping it. Each track has a machine amp level and a separate internal-mixer level. The amp level is before the sends, so existing effect tails can continue after the dry voice ends.

There are initially two shared send buses, delay and reverb. A track's send amount belongs to that track: p-locking the snare's delay send does not change the hi-hat's send. FX settings such as delay feedback belong to the shared buses, so a p-lock changing feedback affects that shared effect. One FX settings sequence track controls the shared send effects; one step may carry multiple p-locks. Each master effect has its own sequence track, controlling that effect's own parameters. This ownership model avoids conflicts between separate tracks locking the same shared parameter.

The FX settings sequence and master-effect sequences are stored per pattern, follow its master cycle, and may use their own lengths and rates. They contain parameter changes only, without sound triggers. Every effect parameter can be controlled on a step, and a step may lock multiple parameters.

The internal stereo mixer is followed by independent master drive and compressor stages, in that order, then stereo output. The per-track drive and master drive are separate instances with independent settings and sequences.

## Resonators and performance effects — 12 November 2026

The owner requested Hortator-like resonators and our own performance-effect implementation. Begin with an audio-excited DaisySP Resonator audition and compare desired behavior with Hortator. Placement (track insert, send or master), instance count, dry/wet controls, excitation source, tuning/key-follow and tail/reset behavior remain open. The diagram above is preserved until routing is decided. Self-excited modal/string voices are a separate machine option, not equivalent to processing track audio through a resonator. Performance-effect choices, gestures, placement and release behavior also remain to be settled before implementation. See [software plan](../software.md).

## Questions to settle

1. Any additional master effects beyond drive and compressor.
2. Filter types, controls and bypass behavior for the two per-track filters.
3. Internal mixer level and send behavior should follow the Digitone manual; review and settle those details from the reference before implementation.

## Interview record

### Settled so far

- One active voice per track; a new hit or machine-change lock replaces that voice.
- Per-track chain has two filters, then drive and amp level.
- The two per-track filters are independent stages with their own types and settings.
- Amp is before effect sends; effect tails continue after the dry voice ends.
- Each track has independent delay and reverb send amounts feeding shared buses.
- One FX settings sequence track controls the shared delay and reverb settings; its steps can contain multiple parameter locks.
- Each master effect has its own sequence track, controlling only that effect's parameters.
- FX sequence tracks are pattern-specific, follow the pattern cycle, and may have independent lengths/rates.
- FX sequence tracks contain parameter changes only; every parameter may be locked per step, with multiple locks on one step.
- Each track has a separate level in the internal stereo mixer, after its amp level.
- Master effects follow the internal mixer: separate master drive then compressor, followed by stereo output. Per-track and master drive are independent effect instances.
- Mixer/send routing and mix-level behavior should follow Digitone; details are deferred to manual review.
