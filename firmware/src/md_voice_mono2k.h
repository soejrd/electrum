/* SPDX-License-Identifier: GPL-3.0-only
 * md_voice_mono2k.h - the MONO2K oscillator models and FM+STAT as md_voice voices.
 *
 * Same behavior as core/mono_synth.cpp (MonoSynth), in C with caller-owned state, so
 * the Seed can run them next to the MD voices: 16-sample int16 blocks from
 * vendor-src/mono2k/synth.c, a 128-sample attack and 441-sample release on the gate,
 * linear velocity. FM+STAT uses synth.c's M_FMS case, the same arithmetic as core/fm_stat.cpp.
 *
 * md_voice has no note, velocity or gate, so they are set here; a trigger holds the
 * gate for the last gate length (default 4410 samples, as md::Trigger). Between hits,
 * once the release has reached zero, the synth is not run (it starts again from its
 * trigger reset; free-running phases then differ from MonoSynth, which keeps running).
 */
#ifndef MD_VOICE_MONO2K_H
#define MD_VOICE_MONO2K_H
#include "md_voice.h"
#ifdef __cplusplus
extern "C" {
#endif

#define MD_VOICE_MONO2K(X) \
    X(gnd_sin) X(gnd_nois) X(gnd_perc) X(sid_6581) X(fm_par) X(fm_dyn) \
    X(swav_saw) X(swav_pul) X(swav_ens) X(digi_wav) X(vox_6) X(fm_stat)
#define MD_VOICE_MONO2K_DECLARE(v) extern const md_voice md_voice_m2k_##v;
MD_VOICE_MONO2K(MD_VOICE_MONO2K_DECLARE)
#undef MD_VOICE_MONO2K_DECLARE

/* Bytes reserved for synth.c's context; md_voice_m2k_fits() checks it against m2k_synth_size(). */
#define MD_VOICE_M2K_CONTEXT_BYTES 2560u
int md_voice_m2k_fits(void);

/* Note (MIDI, 60 default) and velocity 0..127 (127 default) for the next trigger, and
 * its gate length in 44.1 kHz samples (0 = hold until md_voice_m2k_release). */
void md_voice_m2k_note(void *state, int note, unsigned velocity, unsigned gate_samples);
void md_voice_m2k_release(void *state);
/* SID MSRC: the note of the track it follows. */
void md_voice_m2k_external(void *state, int note);
/* True while the synth is being run (gate on or release not finished). */
int md_voice_m2k_awake(const void *state);

#ifdef __cplusplus
}
#endif
#endif
