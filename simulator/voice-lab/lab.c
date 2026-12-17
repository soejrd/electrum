/* SPDX-License-Identifier: MIT
 * lab.c - the browser side of the voice lab: one MD voice instance per WebAssembly
 * module. build.sh links it twice, with the voices built as on the desktop
 * (exact.wasm) and with MD_VOICE_TRIM=1 (trim.wasm), so the page can play both. */
#include "md_voice.h"
#include <stddef.h>
#include <stdint.h>

#define VOICES(X) \
    X(trx_bd) X(trx_sd) X(trx_xt) X(trx_cp) X(trx_rs) X(trx_cb) X(trx_ch) X(trx_oh) X(trx_cy) X(trx_ma) X(trx_cl) \
    X(trx_xc) X(trx_b2) \
    X(efm_bd) X(efm_sd) X(efm_xt) X(efm_cp) X(efm_rs) X(efm_cb) X(efm_hh) X(efm_cy) \
    X(pi_bd) X(pi_sd) X(pi_mt) X(pi_ml) X(pi_ma) X(pi_rs) X(pi_rc) X(pi_cc) X(pi_hh)
#define DECLARE(v) extern const md_voice md_voice_##v;
VOICES(DECLARE)
#define ENTRY(v) &md_voice_##v,
static const md_voice *const voices[] = { VOICES(ENTRY) };
enum { COUNT = sizeof voices / sizeof voices[0], FRAMES = 4096 };

/* No libc here. */
void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *p = d; const unsigned char *q = s;
    if (p < q) while (n--) *p++ = *q++; else { p += n; q += n; while (n--) *--p = *--q; }
    return d;
}

static _Alignas(64) unsigned char state[16384];
static float out[FRAMES];
static unsigned current = COUNT;

unsigned lab_count(void) { return COUNT; }
const char *lab_name(unsigned i) { return i < COUNT ? voices[i]->name : ""; }
unsigned lab_controls(unsigned i) { return i < COUNT ? voices[i]->control_count : 0; }
const char *lab_control_name(unsigned i, unsigned c)
{ return i < COUNT && c < voices[i]->control_count ? voices[i]->control_names[c] : ""; }
/* 0 on success; -1 if the voice needs more state than the lab has. */
int lab_select(unsigned i)
{
    if (i >= COUNT || voices[i]->state_bytes > sizeof state) return -1;
    current = i;
    voices[i]->init(state);
    return 0;
}
void lab_set(unsigned c, unsigned v) { if (current < COUNT) voices[current]->set_control(state, c, v); }
void lab_trigger(void) { if (current < COUNT) voices[current]->trigger(state); }
/* Renders `frames` (at most 4096) into the buffer at lab_out(). */
float *lab_out(void) { return out; }
void lab_render(unsigned frames)
{
    if (frames > FRAMES) frames = FRAMES;
    if (current < COUNT) voices[current]->render(state, out, frames);
    else for (unsigned i = 0; i < frames; ++i) out[i] = 0.0f;
}
