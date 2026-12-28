# MONO2K FM+STAT extraction

Source: https://github.com/InigoHernandez/mono2k/tree/95d5763495d961f3ed225f5e4201328934ca4247

GPL-3.0-only; original MONO2K authors, see LICENSE and upstream source history. `stat_block.inc` is the M_FMS arithmetic from firmware/src/m2k_dsp.c, excluding its switch label/break/closing brace. `tables.h` contains unchanged required arrays from firmware/gen/m2k_tables.h. No hardware, sequencer, UI, assets or full track chain imported. Local adapter supplies caller-owned state, 16-sample block buffering, trigger reset and an initial gate/velocity amplitude wrapper. This wrapper is not MONO2K's full amp/filter/effect chain. Personal-use scope.

## Remaining synth families

`synth.c` extracts the oscillator cases M_GSIN/GPRC/GNOI/SID/FMD/FMP/SAW/PUL/ENS/WAV/VOX (also FMS for parity testing) and required helpers from `firmware/src/m2k_dsp.c` and `m2k_core.c` at the same pinned revision. Source comments/arithmetic are retained. Local edits replace track globals with per-instance context, retain only machine state, add `m2k_synth_fine` (hundredths of a control, through the offsets upstream uses for its LFOs), fix the DIGI bank to the original 32 waves and accept an external SID modulation pitch. `synth_tables.h` holds the required unchanged arrays from `firmware/gen/m2k_tables.h`. No upstream UI, sequencer, full effect chain, fonts or 64-wave owner asset bank imported.

MonoSynth supplies the same initial amplitude wrapper as FM+STAT: 128-sample attack, 441-sample release, linear velocity. The Machine interface is mono: GND-NOIS and SWAV-ENS stereo side output is computed internally but not mixed; adding stereo machines needs its own interface/routing work. SID MSRC uses the preceding MD instrument track's last accepted note (track 1 wraps to 16); track processing order means track 1 sees track 16's previous sample. Original six-track routing is not inherited. Hard triggers are supported; legato/glide and full MONO2K amp/filter chain are not ported. Upstream VOX CONS/CLEN/CVOL/V-SW are reserved/unimplemented controls; retained as upstream, not promised audible functions.

`mono_upstream_test`, enabled by `MD_MONO2K_REFERENCE_DIR`, compares all twelve oscillator cases at controls 0/64/127 for 4096 samples each. The reference driver uses the same fixed seeds, note 48 and external note 60. This is bounded oscillator parity, not full-preset or full-instrument parity. `mono_synth_test` covers chunk invariance, independent instances and release.

## Filter reference

`filter_tables.h` copies only the unchanged attack/decay and resonance correction tables from the same pinned `firmware/gen/m2k_tables.h`. `core/track_fx.cpp` retains the quadratic bipolar envelope depths in `m2k_dsp.c`, using DaisySP Svf/OnePole processing. The owner-selected FILTER now uses absolute logarithmic 20 Hz–14.7 kHz cutoffs and explicit HP/LP endpoint bypass, replacing the upstream note-relative mapping; see [requirements](../../requirements.md#filter-pages). This is a float adaptation of MONO2K’s Monomachine-style filter, not measured Machinedrum equivalence or sample-identical MONO2K filtering. Filter coefficients update on a 16-sample cadence and are cached when unchanged; the reference chain’s drive/EQ and machine-specific GND tuning offsets are not imported.

## Seed voices

`src/md_voice_mono2k.c` wraps the same `synth.c` models (FM+STAT as M_FMS) as `md_voice` voices for the Seed, with MonoSynth's gate/velocity wrapper; note, velocity and gate length are set beside the md_voice API. Once the release reaches zero the synth is not run until the next trigger, so free-running phases and noise differ from MonoSynth after the first hit. `m2k_voice_test` checks the first hit is sample-identical to MonoSynth/FmStat and later hits stay within the always-running machine's own loudness range. Used by `seed/voice-bench`; the instrument is unchanged.
