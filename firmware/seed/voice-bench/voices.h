#pragma once
// The thirty MD voices of reference/machines and the twelve MONO2K/FM+ voices
// (src/md_voice_mono2k.c), for the voice bench and its test.
#include "md_voice.h"
#include "md_voice_mono2k.h"
#define VOICE_BENCH_VOICES(X) \
    X(trx_bd) X(trx_sd) X(trx_xt) X(trx_cp) X(trx_rs) X(trx_cb) X(trx_ch) X(trx_oh) X(trx_cy) X(trx_ma) X(trx_cl) \
    X(trx_xc) X(trx_b2) \
    X(efm_bd) X(efm_sd) X(efm_xt) X(efm_cp) X(efm_rs) X(efm_cb) X(efm_hh) X(efm_cy) \
    X(pi_bd) X(pi_sd) X(pi_mt) X(pi_ml) X(pi_ma) X(pi_rs) X(pi_rc) X(pi_cc) X(pi_hh)
#define VOICE_BENCH_M2K_ENTRY(v) &md_voice_m2k_##v,
#define VOICE_BENCH_DECLARE(v) extern "C" const md_voice md_voice_##v;
VOICE_BENCH_VOICES(VOICE_BENCH_DECLARE)
#undef VOICE_BENCH_DECLARE
#define VOICE_BENCH_ENTRY(v) &md_voice_##v,
inline constexpr const md_voice* bench_voices[] = { VOICE_BENCH_VOICES(VOICE_BENCH_ENTRY) MD_VOICE_MONO2K(VOICE_BENCH_M2K_ENTRY) };
#undef VOICE_BENCH_M2K_ENTRY
#undef VOICE_BENCH_ENTRY
inline constexpr unsigned bench_voice_count = sizeof bench_voices / sizeof bench_voices[0];
