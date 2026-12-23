# Instrument requirements

Intended behavior, including features still to build. Current implementation: [README](README.md). Open work: [task board](../TASKS.md). Keep unresolved behavior explicit before implementing it.

## Instrument and patterns

- A standalone instrument for live pattern/bank jamming: MD drum synthesis plus M2K GND, SID, FM, SWAV, DIGI-WAV and VOX synths. Duplicate M2K drum engines are excluded; samples come later. No song arrangement, chords, arpeggiator or scale system.
- Sixteen independent tracks; any machine may appear on any track, including duplicate instances with independent settings. One active voice per track; new hits or machine changes replace it, with machine-specific retrigger/reset behavior.
- Patterns own assignments, sounds and sequences. A pattern’s kit is its collection of track sounds, not a separately shared kit. Complete-pattern JSON is intended; save behavior follows the Digitone II model below.
- Stereo output and stereo USB audio/MIDI. USB recording level is independent of the physical master-volume knob; stream directions, format/rate and playback routing remain open.

## Projects, presets and save/reload

Digitone II model, checked against the local [OS 1.12 manual](../reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf), pp. 16, 27, 29, 35, 41, 52–53, 55–57 and 72–74. Implemented features and remaining storage limits: [firmware README](README.md#pattern-storage).

- +Drive holds projects, reusable kits and presets: up to 128 projects and 2048 library presets. A project has eight banks of sixteen patterns and a 128-preset pool. Digitone also has sixteen songs per project; song arrangement remains outside our current scope.
- Each pattern owns one kit, sixteen tracks, trigs/locks, TRIGGER defaults, BPM, length, swing and time signature. A kit owns sixteen track presets, track/pattern levels, send FX, master drive/compressor and related routing/settings. Presets own machine/sound-page settings, excluding TRIGGER defaults. Future features retain these ownership boundaries.
- Imported kits/presets become independent pattern copies; editing them does not modify the +Drive originals. The project pool supplies presets for per-step preset locks; library presets must first be added to the pool (p. 29).
- Normal edits belong to the active project’s working state; pattern switching does not explicitly save the project. Working edits are retained when returning to a pattern (interpretation of pp. 16, 35 and the normal/perform-kit distinction on p. 55). Startup restores the active working project (p. 16). Loading another project replaces that working state: explicitly save before leaving it (p. 72). Working-state recovery is separate from the explicitly saved project baseline; crash/power-interruption guarantees are not specified in the manual.
- SHIFT+YES captures the entire active pattern as a temporary restore point (owner confirmed). SHIFT+NO restores that snapshot. Without a temporary snapshot, reload the permanently saved pattern, matching Digitone II (p. 52). Owner-selected lifetime: each pattern keeps its own latest temporary snapshot while the project remains active, including across pattern switches. Restarting or loading a project clears all temporary snapshots. This lifetime is our explicit choice where the manual is inconclusive; it does not erase permanently saved patterns.
- SHIFT+SETTINGS saves/overwrites the active project; save-as chooses a slot. SETTINGS supports load/create, clear/delete/rename, save-to, write protection, initialize empty slot and purge unused pool presets without deleting library presets (p. 72).
- Pattern management separately clears, saves or reloads WHOLE PATTERN / KIT DATA / SEQUENCE DATA, with confirmation. Save-to-project requires a saved project; reload-from-project requires a saved pattern and reads the permanent +Drive copy (pp. 73–74).
- Parameter-page+NO restores only that page; TRACK+TRIG+NO restores only that track’s preset. Owner-selected baseline: use the corresponding part of the pattern’s temporary snapshot if present, otherwise its permanently saved pattern. Do not read back from the original library preset or change unrelated sequence data. The manual calls this the “last saved state” without identifying the source (p. 57); this baseline is our explicit choice.
- Global mutes belong to the project; pattern mutes belong to the pattern (p. 27). Both modes work in the MUTE window ([controls](../simulator/README.md)); global mutes are stored with the project. For partial saves/reloads, the selected split is kit = sounds, mixer and FX; sequence = trigs/locks, BPM, TRIGGER defaults, lengths/rates, swing, time signature and pattern mutes. Global mutes remain project-wide. Revisit and verify these boundaries once the remaining parameter pages and sequencing features are implemented; current tempo/TRIGGER editing does not establish the complete save model.
- SHIFT+RECORD / STOP / PLAY copy / paste / clear the pattern outside RECORD, or track sequence in grid RECORD. Held TRIG or PAGE targets that trig (including locks) or sequencer page. Parameter-page copy/paste/clear also exists. Repeating the operation undoes it (p. 52). Shortcut pattern clear clears trigs; menu WHOLE PATTERN clear clears sequence and kit (p. 73). Detailed undo depth/lifetime remains unspecified.
- TRACK+TRIG selects tracks; SHIFT+PATTERN then TRIG 9–16 selects banks A–H, then TRIG 1–16 selects the pattern. Alternatively PATTERN with LEFT/RIGHT selects bank and TRIG selects pattern. Playing pattern changes queue to the cycle boundary (p. 41). Owner decision: sounds ring on until their track’s next hit in the new pattern.
- Until the DATA encoder is fitted SYNTH+YES opens the preset browser (owner confirmed, temporary). PATTERN+YES opens the kits (our choice, not yet confirmed by the owner).
- Owner decisions: clicking the DATA encoder opens the preset browser, SHIFT+click saves the current sound; a new project starts with the sixteen TRX beats in bank A and seven empty banks.
- PRESET replaces QNTIZE at SHIFT+TRIGGER (owner mapping). In grid RECORD, held TRIG+PRESET stores its sound including locks; held TRIG+YES previews it. Chord handling must preserve trigger-page access. Perform-kit mode is a distinct future feature, not the current PERFORM button’s selected behavior.

### Pattern data contract

Use a complete-pattern JSON document with an explicit integer `schema_version` (current version 15; schemas 5/6 migrate AMF encoding, versions 1–4 introduce AMP defaults, and versions 1–3 migrate to the current filter/resonator controls), pattern name, kit and sequence sections. Kit stores sixteen independently owned machine assignments and source/sound bases; sequence stores per-track trigs, source/trigger lock presence and values, TRIGGER bases and pattern timing settings. Identify machines by stable namespaced keys, never picker positions or runtime pointers. Add implemented mixer/FX and sequencing settings to their owning sections; revisit the save/reload split when those features are complete.

Exclude transport position, sounding voices/DSP buffers, held buttons, selected page/track, dialogs, clipboards, temporary snapshots and project-wide mutes from the saved pattern. Keep working state, per-pattern temporary snapshots and permanent saves separate. The portable codec and desktop project storage implement this contract for current controls. Unsupported/corrupt data must fail without partially replacing the active pattern. Revisit coverage and kit/sequence boundaries as remaining parameters are implemented; projects, banks and presets run on the desktop ([firmware README](README.md#pattern-storage)) and in the Seed program, which also has preset locks, their pool and a kit library ([details](seed/instrument/README.md#presets-preset-locks-and-kits)); these have not run on a board yet.

## Sequencing and locks

- Patterns of 1–64 steps with one length and speed, or a length and speed for each track, set in a PAGE SETUP window after the Digitone II. Speeds: 1/8, 1/4, 1/2, 3/4, 1, 3/2 and 2×. Swing 50–80% for the whole pattern ([use](seed/instrument/README.md#length-speed-and-swing)). Per-step microtiming with quantization toward the grid.
- A master cycle queues pattern changes, including across banks; bank browsing alone does not change playback. RESET restarts all tracks together and CHANGE sets when another pattern may take over; without per-track settings both are the pattern's end.
- Locks override bases without overwriting them; unlocked hits restore base. Lock-only steps and temporary bypass of stored locks are required. Bypass names/scope and ringing-tail behavior remain open.
- Every parameter-page setting is intended to be lockable, including machine selection, trigger conditions, mixer and shared FX. Structural-setting boundaries and incompatible machine-lock handling need decisions.
- Percentage and loop conditions (e.g. 1:2, 4:4), retriggers and live hit/encoder recording are required. Live hits add to what is there and keep their exact timing, or go on the step with quantize on ([use](seed/instrument/README.md#live-recording)). Recording encoder moves remains open.
- Swing/slide/accent use Machinedrum as the intended reference; sequencing, retriggers, mixer/sends and master-cycle behavior use Digitone as reference. Review the relevant manual and confirm generation before treating details as agreed behavior.
- Momentary Fill with a custom looping algorithm across playing sounds; exact algorithm, condition interaction and performance gestures remain open.

## Panel behavior

Use AMP as the page name replacing the former DRIVE page. The [AMP page design](../docs/firmware/signal/amp.md) owns its agreed layout and open behavior, including bipolar AM. FX/MOD/mixer layouts and implemented behavior are specified in [their page design](../docs/firmware/signal/fx-mod-mixer.md); page naming does not remove the track-drive DSP stage.

RECORD toggles step editing independently of transport and lock bypass; its LED follows record state. Default trig buttons select tracks and show track hits. In RECORD they edit steps on the selected track. Leaving RECORD cancels pending step gestures.

A tap shorter than 0.5 seconds toggles a step; longer holds leave its trig unchanged. Held steps plus encoders edit locks. Disabling a trig clears source and trigger locks. Lock tiles invert; edited parameter labels show an inverted numeric value for two seconds, then return to names. SOURCE retains long potentiometer needles.

TRIGGER A–H are ROOT, VEL, LEN, COND / RTRG, RATE, MICR, GATE, each with a per-track base and per-step lock (pattern schema 12; see `firmware/src/core/trigger_params.h`). All values are stored 0–127; enumerations map by `v*n/128` and one encoder detent moves one option. ROOT is a MIDI note, VEL 0–127 (ACCENT adds 6 per level). LEN is a plain dial, exponential from 0.5 step (1/32 note) to 64 steps (4 bars), 18 = one step. COND: ALL, P75 P50 P25 P12, loops 1:2 2:2 1:3 2:3 3:3 1:4 2:4 3:4 4:4 (pass counter per pattern cycle since PLAY), FILL / NFILL (FILL key held), 1ST / N1ST (first pass after PLAY). RTRG 1–8 pulses; RATE 1/32 1/24 1/16 1/12 1/8 1/6 1/4 1/3. MICR is ±½ step (64 = on the grid); hits are scheduled one step ahead so early offsets work; retrig pulses may run on past the end of the step. GATE: NOTE one pulse (RTRG ignored), EACH every pulse retriggers, HOLD one trigger with a gate spanning all pulses, REST the step is silent. A rejected probability or condition hit changes no voice. One-shot drum tails survive gate release. Schema 11 and older load with LEN and COND converted to the nearest option (probability to the nearest P-step) and the other values at their defaults.

Current picker/mute gestures are documented once in [simulator controls](../simulator/README.md).

### FILTER pages

FILTER has two pages: page 1 controls the single filter section, page 2 controls the preceding resonator. Pressing FILTER while on either page cycles 1 → 2 → 1. Encoder order is A–D across the top, E–H across the bottom. These controls inherit per-track bases and per-step locks; both pages now have per-track DSP, bases/locks and persistence.

| Page | Top row A–D | Bottom row E–H |
| --- | --- | --- |
| 1 — Filter | ATTACK, DECAY, DELAY, DRIVE | BASE, WIDTH, RES, ENV |
| 2 — Resonator | TUNE, MIX, EXCITE, DECAY | TYPE, TONE, STRCT, POS |

Page 1 is titled FILTER 1/2. It uses a highpass and lowpass in tandem, with the endpoint behavior specified by the supplied Digitone manual excerpt: BASE 0 bypasses the highpass; WIDTH 127 bypasses the lowpass; WIDTH 0 places both cutoffs at the same frequency to form a bandpass; BASE 0 / WIDTH 127 is an exact dry bypass of the filter block. Resonance is bypassed with its corresponding stage. With neutral envelope depths, the filter is independent of trigger pitch. BASE maps logarithmically from 20 Hz to the current SVF ceiling of 14.7 kHz; the upper cutoff uses BASE+WIDTH in the same logarithmic units, saturating to OPEN at 127. This is our selected frequency calibration, not a claim of Digitone coefficient/knob parity.

Encoded range is 0–127; ENV is centered at 64 (−64…+63). Defaults in A–H order: 0, 32, 0, 0, 0, 127, 0, 64. BASE/WIDTH share one double-width symbolic response graph, with independently editable/lockable values. Edited readouts show nominal lower/upper cutoff Hz before envelope/resonance compensation, or OPEN for a bypassed edge. RES controls both HP and LP resonance with their respective correction tables. ENV translates the lower and upper edges together in logarithmic frequency, keeping WIDTH fixed until an edge reaches a limit; raw edges are clamped separately after modulation. DSP/schema-4 storage uses BASE, WIDTH, RES, DELAY, ATTACK, DECAY, ENV, DRIVE order.

The [MONO2K tables](../firmware/vendor-src/mono2k/README.md#filter-reference) provide attack/decay timing, resonance correction and quadratic bipolar envelope depth (7d|d|/256 steps). DELAY waits exponentially from 0 to 2000 ms before the envelope's attack starts, quantized to the 16-sample control cadence. Accepted hits restart both wait and envelope; rejected hits do neither. DECAY 127 holds the peak. DRIVE is a pre-filter saturator: amount 0 is exactly bypassed; increasing it raises input gain up to 16×, soft-clips and partially compensates level before the HP/LP block. It is separate from the later track-drive stage. With DRIVE active the signal can be colored even when both cutoff stages are open; the neutral 0/127 passthrough guarantee assumes zero DRIVE and ENV.

Page 2 follows [Hortator’s resonator](../firmware/vendor-src/hortator/README.md), with the title RESONATOR 2/2. TYPE 0–4 = OFF/STRNG/PIPE/CHORD/MODAL; TUNE MIDI 24–96; remaining controls 0–127. Defaults in physical A–H order: 48, 64, 64, 72, 0, 100, 0, 64. TYPE retains its selected name after editing and takes eight encoder ticks per choice; partial movement clears on direction/context change or session release. DSP/schema-4 storage uses MODEL, TUNE, DECAY, MIX, TONE, STRCT, POS, EXCITE order, with physical encoder/display projection mapping to it.

The resonator always tracks the accepted trigger note one-to-one; TUNE is its transposition relative to MIDI 60. There is no manual KEYF parameter. Existing delay-line interpolation still smooths delay changes, but key tracking is no longer scaled or semitone-limited. EXCITE controls incoming machine audio entering the resonator, before feedback/modal storage: gain = (value/64)², with 0 blocking new input, 64 unity and 127 approximately 4×. Existing tails continue at zero EXCITE; the dry path is unchanged. MIX controls only the output dry/wet balance, so it remains independent of excitation. P-locking EXCITE can stop feeding a ring without muting it. There is no resonator amplitude attack. DECAY retains the physical resonator's 10 ms–10 s T60 ring damping. MIX crossfades dry/wet; TONE damps the loop/modes; STRCT controls stiffness or one of twenty CHORD voicings; POS changes pickup/modal weights. Model changes fade/clear the old ring. Resonator tails receive machine audio before filtering; they are not synthetic note-on exciters. Schema-2/3 migration merges the old resonance settings/locks by maximum into RES, keeps old B-ENV as ENV, initializes DELAY/DRIVE to zero with no locks, and initializes EXCITE to 64 with no locks. Obsolete W-ENV and KEYF/ATTACK/reserved data are discarded after validation. Schema 1 uses the new default filter/resonator values.

These are floating-point adaptations, not verified bit-identical upstream sound. DaisySP coefficients are cached outside sample processing. Hardware cost and owner listening acceptance remain unvalidated. The filter’s two pages are not two separately assignable filter stages.

## Intended audio routing

```text
Trigger (note, velocity, gate, probability) + locks
  → Machine → Resonator → [SRR PRE] → Filter → [SRR POST] → Track drive → Amp
      ├─ dry ────────────────────────────────┐
      ├─ delay send → shared delay return ───┤
      └─ reverb send → shared reverb return ─┤
                         Stereo mixer → Master drive → Compressor → Output
```

Each track has one resonator, one filter section, sample-rate reduction (SRR), drive and amp. SRR selects PRE or POST relative to the filter, after the resonator; track drive stays after the filter/SRR. Amp precedes sends so effect tails can continue after dry sound ends. Each track owns its send amounts and a separate mixer level. One pattern-specific FX sequence controls shared delay/reverb parameters; each master effect has its own sequence. These sequences follow the master cycle, may have independent lengths/rates, and contain parameter changes only, including multiple locks per step. Shared FX locks affect their entire bus.

Track PRE/POST SRR and three-type variable-curvature drive, post-amp sends, mixer levels, master drive/compressor and their current tail/reset behavior are implemented as specified in the [FX/MOD/mixer design](../docs/firmware/signal/fx-mod-mixer.md). MOD has exactly two LFOs per track. SHIFT+FX directly cycles the shared Delay/Reverb FX setup pages, with per-master-step locks; no chorus or external-input mixer is selected. Independent shared-FX/master sequence lengths/rates remain future work. Master drive then compressor is the current agreed order. The per-track audio-excited resonator and FILTER mappings are specified above; compare sound and measure Seed capacity before hardware acceptance. Self-excited modal/string voices are separate machine options. Custom performance effects need an agreed first set, gestures, routing, release/reset rules and buffer limits; no whole Hortator application/performance-code port is selected.

Reference manuals: [Machinedrum](../reference/ELEKTRON_SPS1UWMKII_ENG.pdf), [Digitone II](../reference/Digitone-2-User-Manual_ENG_OS1.12_261008.pdf).
