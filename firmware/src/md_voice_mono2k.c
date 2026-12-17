/* SPDX-License-Identifier: GPL-3.0-only
 * md_voice_mono2k.c - see md_voice_mono2k.h. */
#include "md_voice_mono2k.h"
#include <string.h>

unsigned m2k_synth_size(void);
void m2k_synth_reset(void *);
void m2k_synth_controls(void *, const uint8_t *);
void m2k_synth_trig(void *, int);
void m2k_synth_block(void *, int, int, int16_t *);
void m2k_synth_external(void *, int);

typedef struct {
    union { unsigned char bytes[MD_VOICE_M2K_CONTEXT_BYTES]; double align; } synth;
    int model, note, next_note;
    unsigned gate, gate_left, gate_samples, pos;
    float level, velocity, next_velocity;
    uint8_t knobs[8];
    int16_t block[16];
} m2k_voice;

int md_voice_m2k_fits(void) { return m2k_synth_size() <= MD_VOICE_M2K_CONTEXT_BYTES; }

static void m2k_init(void *p, int model)
{
    m2k_voice *v = (m2k_voice *)p;
    memset(v, 0, sizeof *v);
    m2k_synth_reset(v->synth.bytes);
    memset(v->knobs, 64, sizeof v->knobs);
    m2k_synth_controls(v->synth.bytes, v->knobs);
    v->model = model;
    v->note = v->next_note = 60;
    v->velocity = v->next_velocity = 1.0f;
    v->gate_samples = 4410u;
    v->pos = 16u;
}

static void m2k_set_control(void *p, unsigned i, unsigned value)
{
    m2k_voice *v = (m2k_voice *)p;
    if (i >= 8u) return;
    v->knobs[i] = (uint8_t)(value > 127u ? 127u : value);
    m2k_synth_controls(v->synth.bytes, v->knobs);
}

static void m2k_trigger(void *p)
{
    m2k_voice *v = (m2k_voice *)p;
    m2k_synth_trig(v->synth.bytes, v->model);
    v->note = v->next_note;
    v->velocity = v->next_velocity;
    v->gate = 1u;
    v->gate_left = v->gate_samples;
    v->pos = 16u;
}

static void m2k_render(void *p, float *out, unsigned frames)
{
    m2k_voice *v = (m2k_voice *)p;
    const float attack = 1.0f / 128.0f, release = 1.0f / 441.0f, scale = 1.0f / 32768.0f;
    unsigned i = 0;
    while (i < frames) {
        if (!v->gate && v->level == 0.0f) { /* asleep: silent until the next trigger */
            memset(out + i, 0, sizeof(float) * (frames - i));
            v->pos = 16u;
            return;
        }
        if (v->pos == 16u) { m2k_synth_block(v->synth.bytes, v->model, v->note, v->block); v->pos = 0u; }
        unsigned n = 16u - v->pos;
        if (n > frames - i) n = frames - i;
        const float g = v->velocity * scale;
        for (unsigned k = 0; k < n; ++k) {
            if (v->gate) {
                v->level += attack; if (v->level > 1.0f) v->level = 1.0f;
                if (v->gate_left && --v->gate_left == 0u) v->gate = 0u;
            } else {
                v->level -= release; if (v->level < 0.0f) v->level = 0.0f;
            }
            out[i + k] = (float)v->block[v->pos + k] * v->level * g;
        }
        v->pos += n; i += n;
    }
}

void md_voice_m2k_note(void *p, int note, unsigned velocity, unsigned gate_samples)
{
    m2k_voice *v = (m2k_voice *)p;
    v->next_note = note;
    v->next_velocity = (float)(velocity > 127u ? 127u : velocity) / 127.0f;
    v->gate_samples = gate_samples;
}
void md_voice_m2k_release(void *p) { ((m2k_voice *)p)->gate = 0u; }
void md_voice_m2k_external(void *p, int note) { m2k_synth_external(((m2k_voice *)p)->synth.bytes, note); }
int md_voice_m2k_awake(const void *p) { const m2k_voice *v = (const m2k_voice *)p; return v->gate || v->level != 0.0f; }

#define M2K_VOICE(id, label, number, model, c0, c1, c2, c3, c4, c5, c6, c7) \
    static const char *const m2k_names_##id[8] = { c0, c1, c2, c3, c4, c5, c6, c7 }; \
    static void m2k_init_##id(void *p) { m2k_init(p, model); } \
    const md_voice md_voice_m2k_##id = { label, number, 8u, m2k_names_##id, sizeof(m2k_voice), \
        m2k_init_##id, m2k_set_control, m2k_trigger, m2k_render };

/* Catalog machine number (gen_emulator_catalog.py), synth.c model (its enum) and
 * control names (its case comments). */
M2K_VOICE(gnd_sin,  "GND-SIN",  129,  0, "FOLD", "SUB",  "NOIS", "PDEP", "PDEC", "CLIK", "HARM", "TUNE")
M2K_VOICE(gnd_perc, "GND-PERC", 131,  1, "COLR", "S&H",  "META", "MSPR", "PDEP", "PDEC", "GRIT", "-")
M2K_VOICE(sid_6581, "SID-6581", 132,  2, "PW",   "PWAD", "PWRS", "WAVE", "MOD",  "MSRC", "MFRQ", "TUNE")
M2K_VOICE(fm_stat,  "FM+STAT",  128,  3, "1FRQ", "1FIN", "1ENV", "1FB",  "2FRQ", "2VOL", "TONE", "TUNE")
M2K_VOICE(fm_dyn,   "FM+DYN",   134,  4, "1FRQ", "1FEN", "1VOL", "1VEN", "2FRQ", "2ENV", "2FB",  "TUNE")
M2K_VOICE(swav_saw, "SWAV-SAW", 135,  5, "UNIL", "UNIW", "UNIX", "DRFT", "SUBX", "SUB1", "SUB2", "TUNE")
M2K_VOICE(swav_ens, "SWAV-ENS", 137,  6, "PCH2", "PCH3", "PCH4", "WAVE", "PW",   "CHRL", "CHRW", "TUNE")
M2K_VOICE(digi_wav, "DIGI-WAV", 138,  7, "WAVE", "SCAN", "STIM", "SYNC", "BITS", "DTUN", "MIX2", "STEP")
M2K_VOICE(vox_6,    "VOX-6",    139,  8, "VOC1", "VOC2", "V-SW", "VOIC", "CONS", "CLEN", "CVOL", "TUNE")
M2K_VOICE(fm_par,   "FM+PAR",   133,  9, "1FRQ", "1ENV", "2FRQ", "2ENV", "3FRQ", "3ENV", "TONE", "TUNE")
M2K_VOICE(swav_pul, "SWAV-PUL", 136, 10, "UNIL", "UNIW", "SUB1", "SUB2", "PW",   "PWAD", "PWRS", "TUNE")
M2K_VOICE(gnd_nois, "GND-NOIS", 130, 14, "ST",   "RED",  "STON", "-",    "-",    "-",    "-",    "TUNE")
