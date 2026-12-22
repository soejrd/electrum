# FX, MOD and mixer

Implemented in the portable core and desktop emulator. Owner scope: exactly two per-track LFOs; track SRR, BITS, six-type biased drive with TONE and delay/reverb sends; mixer/master on SHIFT+MOD. SHIFT+FX directly cycles shared FX setup page 1 (Delay) ↔ page 2 (Reverb). The Digitone II OS 1.12 manual, pp. 62–70, supplies the interaction/control reference. Local DSP calibrations below are adaptations, not Elektron sound or coefficient parity.

## Track FX

| Row | A | B | C | D |
| --- | --- | --- | --- | --- |
| Top | DRIVE | BIAS | TONE | TYPE |
| Bottom | DELAY SEND | REVERB SEND | SRR | BITS |

All controls use 0–127 except TYPE (0–5: SOFT, SCRM, DIST, FUZZ, FOLD, HARD; a switch, eight ticks per change). Defaults in physical A–H order: 0, 64, 64, SOFT, 0, 0, 0, 0. BIAS and TONE are neutral at 64; BITS 0 is off (1–127 leave 15 down to 2 bits of magnitude). Delay and reverb sends use the concentric-circle and filling-cube symbols from the supplied Digitone reference; master returns and shared-effect controls reuse them.

Routing: machine → resonator → filter → SRR → BITS → drive (type, BIAS) → TONE → AMP envelope/AM/volume/pan → mixer level → dry and sends. SRR sits after the filter; the former PRE/POST switch is gone. Drive runs 2× oversampled (linear interpolation) and removes the DC that BIAS would add; every type is level-matched by 1/sqrt(gain). Types: SOFT tanh, SCRM biased tube-style soft clip, DIST algebraic knee, FUZZ exponential, FOLD triangle wavefolder, HARD clamp. TONE below 64 is a one-pole low-pass (20 kHz down to 400 Hz), above 64 a high-shelf tilt. These are first-pass curves, not yet tuned by ear.

Stored layout (stable indices, pattern schema 10): 0 SRR, 1 DRIVE, 2 BIAS, 3 delay send, 4 reverb send, 5 TONE, 6 TYPE, 7 BITS. Schema 9 and older load with BIAS and TONE at 64, BITS 0, and the old SOFT/HARD/FOLD types mapped to SOFT/HARD/FOLD in the new list; old CURVE and PRE/POST values and locks are dropped. LFO destinations 33–37 keep their slots (SRR, DRIVE, BIAS, DEL, REV); TONE and BITS are appended as destinations 39 and 40 so stored patterns keep their meaning; the destination list shows them last in the FX section. Track mixer level 100 is unity, 0 silent, 127 gives 1.27× gain; it affects both dry and sends. Sends are linear 0–127. Muting blocks the track's dry signal and new send input while shared tails continue. Existing track DSP continues to advance while muted.

### Still open from the agreed redesign

- Approach: use full circuit models as the desktop reference, then build a light per-track version of each type (pre-emphasis filter, anti-aliased clipper fitted to the reference, post tone filter), A/B them by ear and measure the cost per track on Seed. Full circuit models on sixteen tracks are expected to be too heavy (unmeasured). Neural captures are not used: each is a snapshot at one drive setting and expensive.
- Sources: [BYOD](https://github.com/Chowdhury-DSP/BYOD) (GPL-3, pedal circuit models; module list still to check), [chowdsp_wdf](https://github.com/Chowdhury-DSP/chowdsp_wdf) (BSD-3, wave digital filter engine), [ADAA notes](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html) (cheap anti-aliasing for clippers), [TS-808-Ultra](https://github.com/JamesStubbsEng/TS-808-Ultra) (Tube Screamer WDF model, license to check). GPL-3 is acceptable: the firmware already includes GPL-3 sources (MONO2K, Hortator) under personal-use scope.
- Per-type circuit modelling (pre-emphasis, fitted anti-aliased clippers) and listening tests; cost per track on Seed is not measured.
- State (22 December 2026): after a first listening round the owner asked for fewer types and far more drive at the top, from nothing to extreme like DIST of TRX-B2. The candidate in `firmware/src/core/drive.h` has four: OVER (replaces SOFT, SCRM and HARD: soft knee when low, almost a square at 127), RAT (was DIST), FUZZ and FOLD. Gain rises with the square of DRIVE, as B2's DIST does (1 to 118 times there). OVER's knee is one step of the Digitakt II overdrive curve, which clamps and applies y(2-|y|) three times at a gain of 8, according to the [digikit project](https://github.com/ElekLabs/digikit/pull/275); not checked here. The Machinedrum manual does not say which curve its track DIST uses. BIAS makes the clipping lopsided (even harmonics) and follows the level of the sound, so that it does not shorten the decay. The instrument still has the six first-pass curves; the four replace them after the owner's approval of the sound ("veel beter", 22 December; BIAS then changed), and stored patterns then need the six old type numbers mapped to four. Only RAT's clipping stage was compared with a circuit model. `firmware/tools/drive_measure.cpp` measures loudness, aliasing, circuit match and desktop time, and makes the level table. `simulator/drive-ab/` builds the drive section of the owner's Filter A/B page (last round against this one). On the desktop the new types take 4 to 20 times as long as the ones in the instrument; the cost per track on Seed is not measured.
- Shared effect returns: D.RET/R.RET left MASTER (done). Each effect's VOL on its Delay/Reverb setup page is its return level; MASTER keeps VOL and DRIVE.

## FX-SETUP

SHIFT+FX enters Delay from another view, then cycles Delay ↔ Reverb on repeated presses. There is no picker. The headers read DELAY 1/2 and REVERB 2/2. UP/DOWN also switches Delay/Reverb; NO or plain FX returns to track FX. These are parameter pages, so deliberate held-step lock gestures can continue across their page changes; disconnect still releases all held inputs.

| Page | A–D | E–H |
| --- | --- | --- |
| Delay | TIME, PING, WIDTH, FDBK | HPF, LPF, REV, VOL |
| Reverb | PRE, DEC, FREQ, GAIN | HPF, LPF, WIDTH, VOL |

HPF/LPF share one 50×19 frequency-response bar using independently positioned absolute cutoff guides and the FILTER BASE/WIDTH frame. Cutoffs keep their HPF/LPF names and values. Reverb FREQ/GAIN share a shelving-response graph matching the supplied reference: FREQ moves the knee/dotted guide; GAIN moves the right shelf height. Each half remains independently editable and lock-inverted.

DATA changes the selected effect's VOL, independently of the additional return gain on MASTER. Defaults are Delay `24, ON, 127, 46, 0, 127, 0, 100`; Reverb `0, 72, 100, 90, 0, 127, 127, 100`. VOL 100 is unity. These are local algorithms, not Digitone coefficient or sound parity.

Delay TIME is 1–128 in 128th notes relative to BPM; 24 gives a dotted eighth note. PING toggles cross-feedback with the two-position switch. With PING on, bipolar WIDTH controls stereo spread/reversal (64 mono); with PING off it pans the mono return. Feedback spans 0–97%. HPF/LPF are logarithmic 20 Hz–20 kHz, with HPF zero and LPF 127 bypassed. REV sends the delay return into reverb. TIME/BPM changes move the tap immediately. The bounded delay buffer holds eight seconds at the minimum 30 BPM.

Reverb is a four-line damped stereo feedback-delay network. PRE spans 0–250 ms; DEC sets nominal feedback T60 from 0.1–10 s. FREQ sets the feedback shelving crossover from 200 Hz–16 kHz; GAIN controls retained high-frequency content from 5–100%. HPF/LPF filter the input with the same endpoints as delay. WIDTH spans mono to full stereo. The predelay buffers hold 250 ms. Time/filter edits retain tails; STOP and whole/kit reload clear shared buffers, while page/sequence reload preserve them. Transition smoothing remains future work.

## MOD

MOD cycles LFO 1 ↔ LFO 2. Both are independent for every track.

| Row | A | B | C | D |
| --- | --- | --- | --- | --- |
| Top | SPD | MULT | FADE | DEST |
| Bottom | WAVE | SPH / SLEW | MODE | DEP |

SPD, FADE and DEP store 0–127 with 64 representing zero; OLED edited values show −64…+63. Positive/negative SPD runs forward/backward. MULT offers powers of two from 1 to 2048, first twelve relative to BPM (B), then twelve relative to fixed 120 BPM (F). A cycle spans `2048 / (abs(SPD) × MULT)` sixteenth-note steps. Zero SPD stops phase progression.

WAVE offers TRI, SINE, SQR, SAW, EXPO, RAMP and RAND. EXPO/RAMP are unipolar; others are bipolar. SPH sets the starting phase in 1/128 cycles. RAND uses this control as SLEW between deterministic random values. FADE below zero fades in; above zero fades out; zero bypasses fading. Fade time maps exponentially from 10 ms to 10 s. DEP scales the waveform into signed parameter units. Default SPD is +16, BPM MULT is 16, FADE/DEP are zero, DEST is OFF, WAVE is TRI, SPH is zero, MODE is FREE.

MODE: FREE keeps phase running across accepted hits; TRIG restarts at SPH; HOLD latches the running waveform at each accepted hit; ONE/HALF restart and stop after one/half cycle. Rejected probability hits do not retrigger LFOs or fades. Modes and waveforms use eight encoder ticks per choice; partial movement clears on direction/context change or session release.

DEST selects OFF, SOURCE A–H, FILTER, RESONATOR, AMP, the five original FX parameters (SRR, DRIVE, BIAS, DEL, REV), track LEVEL, then TONE and BITS. Destinations follow canonical storage order, with persistent names on the OLED. Selection is immediate; the Digitone destination audition/YES/NO dialog and section snapping are not implemented. There is no LFO-to-LFO, machine-selection, trigger, shared-bus or master destination.

Both LFO outputs add to the current lock-resolved parameter and clamp to its range; neither overwrites a stored base/lock. Source modulation preserves the sounding hit's source locks. Phase advances per audio sample; parameter projection uses the instrument's absolute 16-sample cadence, independent of callback size. Modulated discrete controls select clamped integer values. The display shows editable bases/locks, not an LFO oscilloscope or instantaneous modulated control position.

## Mixer and master

SHIFT+MOD enters levels 1–8 from other views, then repeated SHIFT+MOD presses cycle levels 1–8 → levels 9–16 → MASTER → COMPRESSOR → levels 1–8. UP/DOWN remains available for navigation through the same four pages. MASTER B is master DRIVE. UP/DOWN visits levels 1–8, levels 9–16, MASTER and COMPRESSOR. The track mixer uses eight vertical bars: each is 5 native pixels wide, with 8 clear pixels between bars (13-pixel pitch), starting at x=31. Top caps are at y=15; dotted centre guides descend to y=56; the fills rise from y=56, and track numbers occupy y=59–63. Headers identify the current mixer-family page: MIXER 1/4, MIXER 2/4, MASTER 3/4 and COMP 4/4. They remain visible during edits; held-step readouts fit separately before the transport counters. Active locks invert only their bar column; edited labels temporarily show the numeric level. On level pages A–H always edit the labeled track, independently of the selected voice. LEVEL/DATA edits pattern volume on every mixer page; 100 is unity. Outside the mixer it retains tempo editing.

MASTER A–B: pattern VOL and master DRIVE; C–H are inactive. The returns of the shared effects are set by each effect's own VOL on its DELAY/REVERB setup page (100 is unity). Track FX DEL/REV control the sends; the effects do not feed tracks into themselves. Master drive uses the same saturator with fixed curvature 64 and occurs after summing dry/returns, before compression. Pattern volume follows compression, independently of the unconnected physical MASTER pot. Drive defaults to zero.

COMPRESSOR A–H: THR, ATK, REL, MUP / RAT, SCS, SCF, MIX. Threshold maps −60…0 dBFS, attack 0.1–100 ms, release 10 ms–3 s, makeup 0–24 dB. Ratio choices are 1.5, 2, 3, 4, 6, 8, 16, 20. Sidechain chooses the complete mix or any individual track; mute/level/pan affect the track sidechain. SCF is bipolar LP/HP filtering of the detector (64 bypass), logarithmically 20 Hz–10 kHz. MIX blends dry and compressed output for parallel compression. Defaults: threshold 0 dBFS, ATK 16, REL 64, MUP zero, ratio 2, MIX sidechain, SCF bypass, MIX zero (dry/compressor off). Saved patterns retain their explicitly stored MIX. The stereo-linked peak detector is a local implementation; gain-reduction metering and external-input/routing options are absent.

## Locks and storage

FX, both LFOs and mixer levels support held-step locks. Mixer locks target the labeled track at the held step, rather than the selected voice. Their locks apply on accepted hits and retain the existing ringing-tail semantics. Disabling a track trig clears all its track lock banks.

Master, compressor, delay and reverb have independent eight-value lock banks for each of the sixteen master steps. Held-step editing on their pages changes the global bank, independent of track selection. Each master step resolves these locks, even with no track trigs; unlocked steps restore bases. Independent lengths/rates and more general shared-effect sequencing remain pending. Track trig deletion does not delete the separate master sequence.

Schema 11 adds the ACCENT and SLIDE step patterns and accent level to the sequence part (schema 10 reworked the track FX page; see above). It stores FX/LFO bases with track sound data, mixer levels with kit data, and master/compressor/shared-effect bases with kit data. Shared-effect settings use `kit.send_fx`; their locks use `sequence.send_fx_locks`. Track FX storage preserves the existing first five indices and adds SR.RT at index 5 and TYPE at index 6. All locks belong to sequence data. Schemas 1–8 introduce the shared-effect defaults and no shared locks. Schema 8 migrates the former reserved FX slots to POST/SOFT with absent new switch locks; invalid legacy reserved values are rejected. Schemas 1–7 introduce the earlier FX/LFO/mixer defaults; prior migrations remain supported. Whole/kit/sequence save/reload preserves these boundaries. Preset reload includes FX/LFOs and excludes mixer/master. FX+NO reloads the originating FX/Delay/Reverb page; MOD+NO reloads the originating LFO/mixer/master/compressor page from the temporary snapshot, falling back to permanent state. Either level page reloads all sixteen mixer bases; page reload never replaces sequence locks. Temporary, permanent and restart recovery use the existing storage policy.

## Result

Validation: eight native CTests, all existing emulator interaction/storage/filter/AMP regressions and the `native_mix_fx.py` and `native_fx_setup.py` regressions; 4,564 native/WASM display frames with output guards and ASan/UBSan. Tests cover LFO timing/direction/modes, insert types/bypass/curvature, actual PRE/POST routing, delay timing/feedback, reverb predelay/decay, dry-by-default compression/sidechain, assigned-versus-cursor picker styling, four-page mixer cycling and wraparound, direct FX cycling and pixel-exact bar geometry, locks, persistence/migration and callback-size invariance. Browser legibility/listening acceptance and Seed CPU/RAM/hardware execution remain unvalidated. The local WASM-only compiler cannot produce the optional Cortex-M33 compile-check object; browser WASM and native C are checked.
