// SPDX-License-Identifier: GPL-3.0-only
// Extracted from MONO2K 95d5763. Local context replaces upstream track globals.
#include <stdint.h>
#include <string.h>
#include "synth_tables.h"

#define CLAMP(v,lo,hi) ((v)<(lo)?(lo):(v)>(hi)?(hi):(v))
#define m_set memset
#define m_cpy memcpy
#define M2K_SR 44100
#define M2K_SUB 16
#define P_SYN 0
#define P_COUNT 8
#define ENS_LEN 1024
#define ENS_GAIN 7119
enum {M_GSIN,M_GPRC,M_SID,M_FMS,M_FMD,M_SAW,M_ENS,M_WAV,M_VOX,M_FMP,M_PUL,M_FXC,M_FXR,M_FXD,M_GNOI};
static inline int32_t sat16(int32_t x) { return x > 32767 ? 32767 : x < -32767 ? -32767 : x; }

static inline int32_t sinp(uint32_t ph)
{
    uint32_t i = ph >> 22, f = (ph >> 6) & 0xFFFFu;
    int32_t a = T_SIN[i], b = T_SIN[i + 1];
    return a + (((b - a) * (int32_t)f) >> 16);
}

/* pitch in 1/64 semitones (MIDI note * 64) to a phase increment per sample */
static inline uint32_t inc_of(int32_t pq6)
{
    if (pq6 < 0) pq6 = 0;
    if (pq6 > 140 * 64) pq6 = 140 * 64;
    int32_t oct = pq6 / 768, r = pq6 - oct * 768;
    int32_t sh = 10 - oct;
    if (sh >= 0) return T_INC_TOP[r] >> sh;
    uint32_t v = T_INC_TOP[r];
    return v > (0x7FFFFFFFu >> (-sh - 1)) ? 0x7FFFFFFFu : v << -sh;
}

/* 64-bit products. On the FM-1 a 32 x 32 -> 64-bit multiply inlined beside a load now and then leaves a register a
 * bit off (felucca-bsp docs/CPU.md): there (M2K_MUL_OUT) these are out of line and use the product at once (their
 * shift), so the multiply completes before any load; tools/fm1/build.py fails a build with a 64-bit multiply beside a
 * load anywhere. Elsewhere they inline, the same results. A product that provably fits 32 bits is a plain multiply */
#define MUL_FN static inline
MUL_FN int64_t mul_sh(int32_t a, int32_t b, int sh) { return ((int64_t)a * b) >> sh; }
MUL_FN uint32_t mulu_hi(uint32_t a, uint32_t b, int sh) { return (uint32_t)(((uint64_t)a * b) >> sh); }
MUL_FN int64_t mul64_sh(int64_t a, int32_t b, int sh) { return (a * b) >> sh; }
/* a b + c d: out of the helper shifted up two (the shift its use), back here (|a b + c d| < 2^61) */
MUL_FN uint64_t dot_x4(int32_t a, int32_t b, int32_t c, int32_t d)
{
    return (uint64_t)((int64_t)a * b + (int64_t)c * d) << 2;
}
static inline int64_t dot(int32_t a, int32_t b, int32_t c, int32_t d) { return (int64_t)dot_x4(a, b, c, d) >> 2; }
/* s a >> 15 and s b >> 15 in one call, each its low word (as a cast to int32_t takes it), the second's high; whole
 * when |a|, |b| < 2^15 */
MUL_FN uint64_t mul2_q15(int32_t s, int32_t a, int32_t b)
{
    return (uint64_t)(uint32_t)(((int64_t)s * b) >> 15) << 32 | (uint32_t)(((int64_t)s * a) >> 15);
}

/* SPDX-License-Identifier: GPL-3.0-only */
/* MONO2K's tracks: a machine, then the Monomachine's chain: HP and LP filters (base / width), amp envelope with
 * distortion, a parametric EQ band, sample rate reduction, the destroy stage (bits, fold, xor), pan, and sends to
 * the track's delay and the bus reverb. Machines are clean-room designs after what is published about the
 * Monomachine's machine families, not ports of its code. Control rate: every M2K_SUB samples. */





/* one ZDF state-variable step; returns lp, writes hp and bp */


/* the track filter's parts, after the Monomachine's (measured, README: Calibration): a ZDF two-pole and a ZDF one-pole
 * on Q24 coefficients and 64-bit products, their states held in range. Each update carries its remainder to the next
 * sample, so a low cutoff settles exactly instead of sticking a few hundred steps off zero */
#define ZS_MAX (1 << 28)
/* the remainders are under 2^30 (2^24): a word each, the FM-1's adds and stores 32-bit */
typedef struct { int32_t s1, s2, a1, a2, a3, k; uint32_t r1, r2; } zsvf_t;  /* a1 a2 a3 Q30, k Q24; r: remainders */
typedef struct { int32_t s, G; uint32_t r; } zop_t;                         /* G Q24 */

/* g, k Q24 (g = tan(pi fc / fs), k = 1 / Q); the one division a block is 32-bit. 1 / den from it alone holds 14
 * bits, and a low cutoff's damping is g k ~1e-5 of den: at 131 Hz HPQ 127 rounded to no damping at all. One Newton
 * step (multiplies only) takes it to Q30. Every value a word: g under 2^26 and k under 2^29 (T_FG, T_EQG; the EQ's
 * deepest cut), den under 2^31, a1 at most 2^30, the step's error e under 2^20 */
static void zsvf_set(zsvf_t *f, uint32_t g, uint32_t k)
{
    int32_t den = (1 << 24) + (int32_t)mul_sh((int32_t)g, (int32_t)(g + k), 24);   /* Q24, 1 .. ~110 */
    int32_t a1 = (int32_t)((0x80000000u / (uint32_t)(den >> 10)) << 13);          /* Q30, ~14 bits */
    int32_t e = (1 << 30) + (int32_t)mul_sh(-den, a1, 24);                          /* Q30: 1 - den a1 */
    a1 += (int32_t)mul_sh(a1, e, 30);
    f->a1 = a1;
    f->a2 = (int32_t)mul_sh((int32_t)g, a1, 24);
    f->a3 = (int32_t)mul_sh((int32_t)g, f->a2, 24);
    f->k = (int32_t)k;
}

static inline void zsvf_tick(zsvf_t *f, int32_t v0, int32_t *lp, int32_t *bp, int32_t *hp)
{
    int32_t v3 = v0 - f->s2;
    int64_t p1 = dot(f->a1, f->s1, f->a2, v3) + f->r1;
    int64_t p2 = dot(f->a2, f->s1, f->a3, v3) + f->r2;
    int32_t v1 = (int32_t)(p1 >> 30), d2 = (int32_t)(p2 >> 30);
    f->r1 = (uint32_t)p1 & ((1u << 30) - 1);                   /* what the shift dropped: p - (p >> 30) * 2^30, the same */
    f->r2 = (uint32_t)p2 & ((1u << 30) - 1);                   /* bits for less work (two's complement) */
    int32_t v2 = f->s2 + d2;
    f->s1 = CLAMP(2 * v1 - f->s1, -ZS_MAX, ZS_MAX);
    f->s2 = CLAMP(2 * v2 - f->s2, -ZS_MAX, ZS_MAX);
    if (lp) *lp = v2;
    if (bp) *bp = v1;
    if (hp) *hp = v0 - (int32_t)mul_sh(f->k, v1, 24) - v2;
}

static inline int32_t zop_lp(zop_t *f, int32_t x)
{
    int64_t p = mul_sh(x - f->s, f->G, 0) + f->r;
    int32_t v = (int32_t)(p >> 24);
    f->r = (uint32_t)p & ((1u << 24) - 1);
    int32_t y = v + f->s;
    f->s = CLAMP(y + v, -ZS_MAX, ZS_MAX);
    return y;
}

/* a plain one-pole, y += G (x - y), G Q24 = 1 - e^(-2 pi fc / fs): GND-NOIS's colour, as fitted (tools/ref/gnoi_fit.py) */
static inline int32_t op_lp(zop_t *f, int32_t x)
{
    int64_t p = mul_sh(x - f->s, f->G, 0) + f->r;
    int32_t v = (int32_t)(p >> 24);
    f->r = (uint32_t)p & ((1u << 24) - 1);
    f->s += v;
    return f->s;
}

/* a Q24 coefficient at a filter position (1/96 octave over MIDI note 0, Q8), between table entries (T_FG or T_FG1:
 * rising, steps under 2^21, so the step's share is a word) */
/* Only machine-owned state; no upstream sequencing, UI, track FX or delay. */
typedef struct {
    uint32_t ph[8],menv[3],lfsr,lfsr2,drng;
    int32_t ms[6];uint8_t eff[8];int32_t mod[8];
    zop_t gn[2][4],vohp;zsvf_t vo[4];
    int64_t vo_pw;int32_t vo_g,vo_v[2],vo_f[2];uint8_t vo_in,vo_gl;
} trk_t;

static inline int32_t P8(const trk_t *t, int id)
{
    int32_t v = (int32_t)t->eff[id] * 256 + t->mod[id];
    return CLAMP(v, 0, 127 * 256);
}
static inline int32_t P7(const trk_t *t, int id) { return P8(t, id) >> 8; }
/* bipolar, -64..63 (Q8) */
static inline int32_t PB8(const trk_t *t, int id) { return P8(t, id) - 64 * 256; }
/* a choice of n */

static uint32_t tq_u32_mid(const uint32_t *T, int32_t q8)       /* (out of line: a modulated value's, rare) */
{
    uint32_t a = T[q8 >> 8], b = T[(q8 >> 8) + 1], f = (uint32_t)q8 & 255u;
    return b >= a ? a + mulu_hi(b - a, f, 8) : a - mulu_hi(a - b, f, 8);
}
static inline uint32_t tq_u32(const uint32_t *T, int32_t q8) { return q8 & 255 ? tq_u32_mid(T, q8) : T[q8 >> 8]; }
static inline int32_t tq_u16(const uint16_t *T, int32_t q8)    /* (16-bit steps by a byte's share: a word) */
{
    int32_t a = T[q8 >> 8], f = q8 & 255;
    return f ? a + ((((int32_t)T[(q8 >> 8) + 1] - a) * f) >> 8) : a;
}

/* a parameter times k, its share of a step too (P7 x k on a whole value; P8 x k under 2^31: k under 66000) */
static inline int32_t PK(const trk_t *t, int id, int32_t k) { return (P8(t, id) * k) >> 8; }

static inline int32_t blep_saw(uint32_t ph, uint32_t inc, uint32_t inv)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    if (ph < inc) {
        uint32_t t = (ph * inv) >> 16;
        int32_t p = 2 * (int32_t)t - (int32_t)((t * t) >> 16) - 65536;
        s -= p >> 1;
    } else if (~ph < inc) {
        uint32_t u = (~ph * inv) >> 16, w = 65536 - u;
        s -= (int32_t)((w * w) >> 16) >> 1;
    }
    return s;
}

static inline int32_t fold16(int32_t y)
{
    int32_t p = (y + 32768) & 0x1FFFF;
    if (p > 65535) p = 131071 - p;
    return p - 32768;
}

static inline uint32_t noise_step(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return x; }

#define GN_A 23460                     /* GND-NOIS's white: 0.716 of full scale (the Monomachine's level) */
#define GN_HR 2                        /* and out of the machine 12 dB down, the chain's input 12 dB up */
#define HOLD_K (M2K_SR * 60u * 8u / M2K_SUB)   /* HOLD's control blocks a step at 1 BPM, Q8 (a step is 1 / 32 beat) */
#define VO_INC_Q16 6382652533ULL      /* VO-6: a phase increment a hertz, Q16 (2^48 / 44100) */
#define VO_R 10                        /* its compressor: the ratio */
#define VO_T 3143                      /* its level where the gain is unity (Q8 log2 of the cascade's rms; tuned) */
#define VO_UP 57                       /* its gain up at most 0.23 dB a ms: Q12 log2 a block */
#define VO_DET 475                     /* its detector, a one-pole on the mean square a block, Q15 (25 ms) */
#define VO_G0 (-16806)                 /* its gain at a trig, Q12 log2 (-24.7 dB: 34.8 under its target at C3 on VOC 64 / 64) */
#define VO_UPT 228                     /* and up from there at a fresh trig 4 x as fast, to its level (the owner's, 1.6.2:
                                        * the Monomachine's 0.23 dB a ms left a 1/16 at 120 quiet; at C3 its level in
                                        * ~40 ms, not ~150) */
#define VO_GL 32                       /* a legato trig's vowel glide: 11.6 ms, blocks (a power of two) */
#define VO_GLS 5
#define VO_NZ 1023                     /* its noise against its voice, Q12 (tuned: alike at VOC 64 / 64) */
#define RG_HR 1                        /* FX-RING out of the machine 6 dB down (its input reaches 1.94 x full scale) */
#define RG_CEIL 65500                  /* FX-RING's input clip, 2.03 x a track's ceiling (T_CLIP) at LEV 100: clean to INP ~82 */
#define PUL_A 3430                     /* SWAVE-PULS's pulse: 0.105 of GND-SIN's sine */
#define PUL_S1 32767                   /* its sine subs, as measured: an octave down at full scale, two at 0.96 */
#define PUL_S2 31500
#define SID_A 24950                    /* SID-6581's peak: a square 2.3 dB under full scale (measured) */
#define SID_MIX0 1024                  /* the triangle AND the saw: its mean over a cycle, of 4096 */
#define SID_MIXA (SID_A * 15 / 32)   /* MIX 9 dB under the triangle */

static const uint16_t METAL_HZ[6] = {205, 304, 370, 523, 540, 800};

/* FM+DYN's depth at a point of its law (Q8 steps, 0..256), between table entries (rising, steps under 2^13) */
static inline uint32_t fmd_at(int32_t v8)
{
    int32_t i = v8 >> 8;
    if (i >= 256) return T_FMDV[256];
    return T_FMDV[i] + (((T_FMDV[i + 1] - T_FMDV[i]) * (uint32_t)(v8 & 255)) >> 8);
}

/* log2 in Q8 of x (x >= 1), and 2^(y / 256) in Q16 (y may be negative) */
static int32_t ilog2_q8(uint32_t x)
{
    if (!x) return 0;
    int p = 31;
    while (!(x >> p)) p--;
    uint32_t m = p >= 8 ? (x >> (p - 8)) & 255 : (x << (8 - p)) & 255;
    return p * 256 + T_LOG2M[m];
}
static uint32_t iexp2_q16(int32_t y)
{
    int32_t i = y >> 8;
    uint32_t f = T_EXP2F[y & 255];
    if (i >= 15) return 0x7FFFFFFFu;
    if (i < -16) return 0;
    return i >= 0 ? f << i : f >> -i;
}

/* FM+'s 24 ratio steps from a knob's 0..127, as the Monomachine's sound steps them (tools/ref/chain_fmstep43.spec): a
 * step begins at 5, 11, 16, 21, 27 .. 117, 123, rounded, where its screen (and the expert's sheet read off it) begins
 * eight of them a value later, at 6, 22, 38 .. 118 */
static inline int fr24(int v) { return (v * 24 + 8) >> 7; }

/* the DRM- drums: voice design after the Erica Synths LXR drum voices (GPL-3.0-only), MONO2K's own fixed point. Their
 * ramps fall a block at the LXR's time laws (T_DRM_RA, T_DRM_RD: its 64-sample steps as four of ours), shaped by its
 * curve: out(1/2) = c / 127, c x / ((127 - c) + (2c - 127) x), x and out Q15, one division a block */
static void mach_trig(trk_t *t,int m){t->menv[0]=t->menv[1]=t->menv[2]=1u<<30; switch(m){
    case M_GSIN: case M_FMS: case M_FMD: case M_FMP:
        t->ph[0] = t->ph[1] = t->ph[2] = t->ph[3] = 0;
        t->ms[0] = t->ms[1] = t->ms[2] = t->ms[3] = t->ms[4] = t->ms[5] = 0;
        /* FM+'s carrier starts half a cycle on from its modulators (its harmonics' phases: a ratio-1 modulator reads
         * turned over, a ratio-2 one not) */
        if (m != M_GSIN) t->ph[0] = 1u << 31;
        break;
    case M_WAV:                        /* (legato: the sync's master too, so it does not jump the new a cycle on) */
        t->ph[0] = t->ph[1] = 0;
        t->ph[2] = 0;
        break;
    case M_SID:                        /* PWRS ON: the PW sweep starts again */
        if (t->eff[P_SYN + 2] >= 64) t->ms[4] = 0;
        break;
    case M_PUL:                        /* the voices start together (the unison's beating says so) */
        t->ph[0] = t->ph[1] = t->ph[2] = 0;
        if (t->eff[P_SYN + 6] >= 64) t->ms[4] = 0;
        break;
    case M_ENS:                        /* the voices start together on a trig (chain_ens18: two trigs alike) */
        t->ph[0] = t->ph[1] = t->ph[2] = t->ph[3] = 0;
        break;
    case M_VOX:                        /* a fresh trig: the compressor's gain from near silence, the fade-in; a legato one
                                        * keeps its level, the new vowel gliding in from the last */
        if (0) {
            t->vo_f[0] = t->vo_v[0];
            t->vo_f[1] = t->vo_v[1];
            t->vo_gl = VO_GL;
        } else {
            t->vo_g = VO_G0;
            t->vo_in = 1;
            t->vo_gl = 0;
        }
        break;
default:break;}}
static inline int32_t gprc_colr(int32_t c, int low)
{
    return low ? T_OP[CLAMP(127 + c * 3 / 2, 20, 127)] : T_OP[CLAMP(c * 8 / 5, 0, 102)];
}

/* the machines: fill blk with 16 samples */
typedef struct {trk_t track;int16_t ens[1024],side[16];int external_pitch;} synth_context;
static void block(synth_context* ctx,int m,int32_t pitch,int16_t* o){trk_t* t=&ctx->track;const uint8_t* e=t->eff;(void)e;switch(m){
    case M_GSIN: {                     /* FOLD SUB NOIS PDEP PDEC CLIK HARM TUNE: the Monomachine's page is TUNE alone, on
                                        * H (CC 55); A..G are MONO2K's own, nothing at init (a sine, as its) */
        int32_t env = (int32_t)(t->menv[0] >> 15);
        int32_t pq = pitch + (PB8(t, P_SYN + 7) >> 7) + ((PK(t, P_SYN + 3, 24) * env) >> 15);   /* TUNE: +-2 semitones */
        uint32_t inc = inc_of(pq);
        t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_ENV_COEF, P8(t, P_SYN + 4)), 31);
        int32_t fold = P8(t, P_SYN + 0), sub = tq_u16(T_VOL, P8(t, P_SYN + 1));
        int32_t noi = tq_u16(T_VOL, P8(t, P_SYN + 2)) >> 1;
        int32_t harm = tq_u16(T_VOL, P8(t, P_SYN + 6));
        int32_t clk = ((int32_t)(t->menv[1] >> 15) * P8(t, P_SYN + 5)) >> 15;  /* 2^15 by 2^15 */
        t->menv[1] = mulu_hi(t->menv[1], 1700000000u, 31);
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t s = sinp(t->ph[0]);
            if (harm) s += (sinp(t->ph[0] * 2) * harm) >> 16;
            if (fold) s = fold16((s * (256 + (fold >> 4))) >> 8);
            if (sub) s += (sinp(t->ph[1]) * sub) >> 15;
            uint32_t n = noise_step(&t->lfsr);
            if (noi) s += (((int32_t)n >> 16) * noi) >> 15;
            if (clk) s += (((int32_t)n >> 16) * clk) >> 15;
            t->ph[0] += inc;
            t->ph[1] += inc >> 1;
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_GPRC: {                     /* COLR S&H META MSPR PDEP PDEC GRIT - */
        int32_t env = (int32_t)(t->menv[0] >> 15);
        int32_t pq = pitch + ((PK(t, P_SYN + 4, 24) * env) >> 15);
        t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_ENV_COEF, P8(t, P_SYN + 5)), 31);
        /* COLR -64..63: darker (a lowpass falling to ~300 Hz) or thinner (a highpass rising to ~5 kHz); between steps too */
        int32_t c8 = PB8(t, P_SYN + 0), colr = c8 >> 8, cf = c8 & 255;
        int32_t a = gprc_colr(colr, c8 < 0);
        if (cf) a += ((gprc_colr(colr + 1, c8 < 0) - a) * cf) >> 8;
        int32_t sh = P8(t, P_SYN + 1);
        uint32_t shinc = sh ? inc_of(pq - 24 * 64 + (sh >> 3)) : 0;
        int32_t meta = tq_u16(T_VOL, P8(t, P_SYN + 2));
        int32_t spread = 256 + PK(t, P_SYN + 3, 6);
        int32_t grit = P8(t, P_SYN + 6) >> 1;                               /* Q7 of a step */
        uint32_t minc[6];
        if (meta) {
            uint32_t base = inc_of(pq) >> 2;                     /* 1 at C4-ish: scale the 808's set by the note */
            for (int k = 0; k < 6; k++) minc[k] = mulu_hi(base, (uint32_t)METAL_HZ[k] * (uint32_t)spread, 13);
        }
        if (!t->ms[2]) t->ms[2] = 1;
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t n;
            int clock = 1;
            if (sh) {
                uint32_t p = t->ph[0];
                t->ph[0] += shinc;
                clock = t->ph[0] < p;
            }
            if (clock) {
                int32_t w = (int32_t)noise_step(&t->lfsr) >> 16;
                if (grit) {            /* GRIT: towards the 93-step loop of an 8-bit console's short noise */
                    uint32_t x = (uint32_t)t->ms[2];
                    uint32_t bit = (x ^ (x >> 6)) & 1u;
                    x = (x >> 1) | (bit << 14);
                    t->ms[2] = (int32_t)x;
                    int32_t nes = (x & 1u) ? 24000 : -24000;
                    w += ((nes - w) * grit) >> 14;                          /* 2^17 by 2^14 */
                }
                t->ms[0] = w;
            }
            n = t->ms[0];
            /* colour: one-pole low (below 64) or the rest of it (above) */
            t->ms[1] += ((n - t->ms[1]) * a) >> 15;
            int32_t s = c8 < 0 ? t->ms[1] : c8 > 0 ? n - t->ms[1] : n;
            if (meta) {
                int32_t m6 = 0;
                for (int k = 0; k < 6; k++) { t->ph[2 + k] += minc[k]; m6 += (t->ph[2 + k] >> 31) ? 5400 : -5400; }
                s = s + (int32_t)mul_sh(m6 - s, meta, 15);                 /* COLR's thin noise and m6 apart: past 2^16 */
            }
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_GNOI: {                     /* ST RED STON - - - - TUNE */
        /* after the Monomachine's GND-NOIS, measured on its OS (tools/ref/chain_gnoi42.spec): white noise, the same at
         * every note (the filter follows the note and TUNE, +-2 semitones). RED colours it: white at 0, pink at 64, red at
         * 127 (white, pink and brown from the same noise, weights fitted, T_RED_W). ST mixes in a second noise coloured
         * alike, ST / 127 of it: in the middle (3 dB louder at 127), or with STON across the stereo, the left hearing
         * the first plus the second and the right the first less it (L/R 0.88 0.60 0.29 0.01 at ST 32 64 96 127) */
        int32_t r8 = P8(t, P_SYN + 1), rf = r8 & 255, rw[3];
        for (int k = 0; k < 3; k++) {                                      /* RED's weights, between steps too */
            const int16_t *w = &T_RED_W[3 * (r8 >> 8) + k];
            rw[k] = rf ? w[0] + (((w[3] - w[0]) * rf) >> 8) : w[0];
        }
        int32_t st = PK(t, P_SYN + 0, 258), on = P7(t, P_SYN + 2) >= 64;      /* st Q15 */
        int16_t *es = ctx->side;
        if (!st && !rw[1] && !rw[2]) {     /* white, the second noise unheard: the first's white alone, the second's
                                            * generator kept in step; the colours' filters stand (ms[0] says so) */
            for (int i = 0; i < M2K_SUB; i++) {
                int32_t w = (((int32_t)noise_step(&t->lfsr) >> 16) * GN_A) >> 15;
                (void)noise_step(&t->lfsr2);
                o[i] = (int16_t)sat16(((w * rw[0]) >> 14) >> GN_HR);          /* w under 23460, the weight 2^14 */
                es[i] = 0;
            }
            t->ms[0] = 1;
            break;
        }
        if (t->ms[0]) { m_set(t->gn, 0, sizeof t->gn); t->ms[0] = 0; }      /* turned up: the colours from rest */
        for (int k = 0; k < 2; k++) {
            t->gn[k][0].G = GN_G0; t->gn[k][1].G = GN_G1; t->gn[k][2].G = GN_G2; t->gn[k][3].G = GN_GT;
        }
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t c[2];
            for (int k = 0; k < 2; k++) {
                int32_t w = (((int32_t)noise_step(k ? &t->lfsr2 : &t->lfsr) >> 16) * GN_A) >> 15;
                int32_t z0 = op_lp(&t->gn[k][0], w), z1 = op_lp(&t->gn[k][1], w), z2 = op_lp(&t->gn[k][2], w);
                /* the one-poles stay within the white's 23460 and the pink's weights sum to 48475: 32 bits */
                int32_t pk = (w * GN_KW + z0 * GN_K0 + z1 * GN_K1 + z2 * GN_K2) >> 12;
                int32_t br = (int32_t)mul_sh(op_lp(&t->gn[k][3], z0), GN_KB, 12);
                c[k] = (int32_t)((dot(pk, rw[1], br, rw[2]) + w * rw[0]) >> 14);
            }
            int32_t n2 = (int32_t)mul_sh(c[1], st, 15);
            /* the headroom: pink and red peak at 2.3 x full scale (3.3 x with ST); the chain takes it back (GN_HR) */
            o[i] = (int16_t)sat16((on ? c[0] : c[0] + n2) >> GN_HR);
            es[i] = (int16_t)sat16(on ? n2 >> GN_HR : 0);
        }
        break;
    }
    case M_SID: {                      /* PW PWAD PWRS WAVE MOD MSRC MFRQ TUNE */
        /* after the Monomachine's SID-6581, measured on its OS (tools/ref/chain_sid36.spec): an oscillator on the note,
         * TRI SAW PULS MIX NOIS at one peak level, band-limited. The pulse's duty is |PW - 64| / 128 (a square at 0
         * and 127, silent at 64); PWAD sweeps PW on from the trig, 2.70 steps a second a step, round and round, PWRS
         * ON starting it again at each trig. A second oscillator at MFRQ (C3 at 0, an octave every 32 steps, the same
         * at every note) or on the previous track's note (MSRC): SYNC plays it in the wave, hard-synced to the note;
         * RING multiplies the two triangles, unipolar, whatever the wave; R+S rings with the second synced */
        uint32_t inc1 = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        int mod = P7(t, P_SYN + 4) >> 5, wave = (P7(t, P_SYN + 3) * 5) >> 7;
        /* (the previous track round the first six, as the Monomachine's: T1's is T6 in any build; T7's T6) */
        uint32_t inc2 = P7(t, P_SYN + 5) >= 64 ? inc_of(ctx->external_pitch)
                                                : inc_of(48 * 64 + PK(t, P_SYN + 6, 24));
        t->ms[4] = (int32_t)(((uint32_t)t->ms[4] + (uint32_t)PK(t, P_SYN + 1, 64)) & 0x7FFFFFu);   /* the sweep, Q16 */
        int32_t pw = ((P8(t, P_SYN + 0) << 8) + t->ms[4]) & 0x7FFFFF;                             /* PW, Q16, 0..128 */
        pw -= 64 << 16;
        uint32_t duty = (uint32_t)(pw < 0 ? -pw : pw) << 9;                  /* of a cycle (2^32): |PW - 64| / 128 */
        int sync = mod >= 2, ring = mod & 1, two = mod == 2;                 /* SYNC: the second is what's heard */
        uint32_t inc = two ? inc2 : inc1, iv = 0xFFFFFFFFu / (inc | 1), iv1 = 0xFFFFFFFFu / (inc1 | 1);
        for (int i = 0; i < M2K_SUB; i++) {
            uint32_t p1 = t->ph[0];
            t->ph[0] += inc1;
            t->ph[1] += inc2;
            if (sync && t->ph[0] < p1)  /* the second restarts half a cycle on with the note's cycle (its partials
                                         * say so), as far into it as the note is */
                t->ph[1] = (1u << 31) + mulu_hi(t->ph[0] * iv1, inc2, 32);
            uint32_t ph = two ? t->ph[1] : t->ph[0];
            int32_t s;
            if (ring) {                /* two unipolar triangles multiplied, its mean taken off (the chain takes the rest) */
                int32_t u1 = (int32_t)((t->ph[0] ^ (uint32_t)((int32_t)t->ph[0] >> 31)) >> 16);    /* 0..32767 */
                int32_t u2 = (int32_t)((t->ph[1] ^ (uint32_t)((int32_t)t->ph[1] >> 31)) >> 16);
                s = (((u1 * u2) >> 14) - 16384) * SID_A >> 16;
            } else if (wave == 0) {
                s = ((int32_t)((ph ^ (uint32_t)((int32_t)ph >> 31)) >> 15) - 32768) * SID_A >> 15;
            } else if (wave == 1) {
                s = blep_saw(ph, inc, iv) * SID_A >> 15;
            } else if (wave == 2) {    /* two saws a duty apart: a pulse between +-SID_A, its mean left (the chain's) */
                s = (blep_saw(ph, inc, iv) - blep_saw(ph - duty, inc, iv) + 32768 - (int32_t)(duty >> 16)) * SID_A >> 15;
            } else if (wave == 3) {    /* MIX: the triangle AND the saw, as the chip combines them, its mean taken off */
                uint32_t tri = (ph ^ (uint32_t)((int32_t)ph >> 31)) << 1;
                s = ((int32_t)((tri & ph) >> 20) - SID_MIX0) * SID_MIXA >> 11;
            } else {                   /* NOIS: the chip's 23-bit register, clocked by bit 19 of the cycle's 24, its 8 */
                if (((ph ^ (ph - inc)) & (1u << 27)) && (ph & (1u << 27))) {     /* output bits */
                    uint32_t x = t->lfsr & 0x7FFFFFu;
                    if (!x) x = 0x7FFFF8u;
                    x = ((x << 1) | (((x >> 22) ^ (x >> 17)) & 1u)) & 0x7FFFFFu;
                    t->lfsr = x;
                    t->ms[0] = (int32_t)(((x >> 13) & 0x80) | ((x >> 12) & 0x40) | ((x >> 9) & 0x20) | ((x >> 7) & 0x10) |
                                         ((x >> 6) & 0x08) | ((x >> 3) & 0x04) | ((x >> 1) & 0x02) | (x & 0x01));
                }
                s = (t->ms[0] * 2 - 255) * (SID_A * 33 / 32) >> 8;    /* 0.3 dB over: as measured */
            }
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_FMS: {                      /* 1FRQ 1FIN 1ENV 1FB 2FRQ 2VOL TONE TUNE */
        /* after the Monomachine's FM+STAT, measured on its OS (tools/ref/chain_fm25.spec): a sine carrier on the note,
         * half GND-SIN's level, phase-modulated by two sine operators side by side. Each operator's ratio on one 24-step
         * table (1/64 .. 4); the first's fine-tuned by 0.75 .. 1.25 and fed back on itself; 1ENV its depth up to 64
         * (index 0 .. 1.56), above 64 that depth decaying from the trig (10 s .. 5 ms); 2VOL the second's depth, the same
         * law to 64 and on to index 14 at 127; both through a lowpass, TONE its cutoff (30 Hz at 0, 1.37 kHz at 64, open at
         * 127), so a high modulator goes in shallower; TUNE +-2 semitones */
        uint32_t inc = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        uint32_t r1 = mulu_hi(T_FMR24[fr24(P7(t, P_SYN + 0))], 192 * 256 + (uint32_t)P8(t, P_SYN + 1), 16);
        uint32_t r2 = T_FMR24[fr24(P7(t, P_SYN + 4))];
        uint32_t i1 = mulu_hi(inc, r1, 16), i2 = mulu_hi(inc, r2, 16);
        int32_t env = P8(t, P_SYN + 2);
        uint32_t k1 = tq_u32(T_FMB, env < 64 * 256 ? env : 64 * 256);
        if (env >= 65 * 256) {         /* the depth from the trig, decaying (T_FMB[64] 32837: a word) */
            k1 = (T_FMB[64] * (t->menv[0] >> 15)) >> 15;
            t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_FMEC, env - 64 * 256), 31);
        }
        uint32_t k2 = tq_u32(T_FMB, P8(t, P_SYN + 5));
        int32_t lp = tq_u16(T_FMLP, P8(t, P_SYN + 6));
        uint32_t kf = tq_u32(T_FMFB, P8(t, P_SYN + 3));
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t m1 = sinp(t->ph[1] + (uint32_t)((t->ms[0] + t->ms[1]) >> 1) * kf);   /* the low word alone */
            t->ms[1] = t->ms[0];
            t->ms[0] = m1;
            /* each modulator through two one-poles at TONE's cutoff on its way to the carrier (at 64, 1.37 kHz: its
             * depth measured 0.88 at 523 Hz, 0.30 at 2 kHz, 0.10 at 4 kHz; the feedback taken before), states Q23 */
            uint64_t d = mul2_q15(lp, m1 * 256 - t->ms[2], sinp(t->ph[2]) * 256 - t->ms[4]);   /* the two firsts */
            t->ms[2] += (int32_t)d;
            t->ms[4] += (int32_t)(d >> 32);
            d = mul2_q15(lp, t->ms[2] - t->ms[3], t->ms[4] - t->ms[5]);                       /* and seconds */
            t->ms[3] += (int32_t)d;
            t->ms[5] += (int32_t)(d >> 32);
            uint32_t pm = (uint32_t)mul_sh(t->ms[3], (int32_t)k1, 8) + (uint32_t)mul_sh(t->ms[5], (int32_t)k2, 8);
            o[i] = (int16_t)(sinp(t->ph[0] + pm) >> 1);
            t->ph[0] += inc;
            t->ph[1] += i1;
            t->ph[2] += i2;
        }
        break;
    }
    case M_FMD: {                      /* 1FRQ 1FEN 1VOL 1VEN 2FRQ 2ENV 2FB TUNE */
        /* after the Monomachine's FM+DYN, measured on its OS (tools/ref/chain_fm26.spec): FM+STAT's carrier and two
         * operators side by side. The first's ratio 1FRQ / 64 (2 at 127), its frequency pushed from the trig by 1FEN (a
         * note-independent amount added before the ratio, up over 64, a quarter of it down under) and falling back; 1VOL
         * its depth, on FM+STAT's law; 1VEN over 64 pushes that law up from the trig by up to 128 of its steps, falling
         * back on 1FEN's time (under 64's depth the push adds twice as fast, and stops there). The second's ratio
         * (2FRQ / 64)^2 (4 at 127), 2ENV its depth or its decay as FM+STAT's 1ENV, 2FB its feedback as FM+STAT's 1FB;
         * TUNE +-2 semitones */
        uint32_t inc = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        int32_t f1 = P8(t, P_SYN + 0), f2 = P8(t, P_SYN + 4);              /* Q8: between steps too */
        int32_t r1 = (f1 << 2) + (f1 > 126 * 256 ? (f1 - 126 * 256) << 2 : 0);   /* Q16, v / 64, 2 at 127 */
        uint32_t r2 = f2 <= 126 * 256 ? ((uint32_t)f2 * (uint32_t)f2) >> 12          /* (v / 64)^2, 4 at 127 */
                                      : (126u * 126u << 4) + ((508u << 4) * (uint32_t)(f2 - 126 * 256) >> 8);   /* to 128^2 */
        int32_t fen = P8(t, P_SYN + 1), ven = P8(t, P_SYN + 3), env = P8(t, P_SYN + 5);
        int64_t b1 = inc;
        if (fen != 64 * 256) {
            int32_t fe = T_FMFEN[fen >> 8];
            if (fen & 255) fe += (int32_t)mul_sh(T_FMFEN[(fen >> 8) + 1] - fe, fen & 255, 8);
            b1 += mul_sh(fe, (int32_t)(t->menv[1] >> 15), 15);
            t->menv[1] = mulu_hi(t->menv[1], tq_u32(T_FMDEC, fen > 64 * 256 ? fen - 64 * 256 : 64 * 256 - fen), 31);
        }
        uint32_t i1 = (uint32_t)(int32_t)mul64_sh(b1, r1, 16), i2 = mulu_hi(inc, r2, 16);
        int32_t vol8 = P8(t, P_SYN + 2);
        int32_t k1 = (int32_t)fmd_at(vol8);
        /* the envelope's 2^15 by a step count, a knob or 64's depth (T_FMDV[64] 32691) fits a word; the turn's not */
        if (ven > 64 * 256) {          /* a push from the trig: 4 steps of the law a step, to 128 */
            int32_t e8 = ((ven < 96 * 256 ? 4 * (ven - 64 * 256) : 128 * 256) * (int32_t)(t->menv[0] >> 15)) >> 15;
            t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_FMDEC, ven - 64 * 256), 31);
            if (vol8 + e8 >= 64 * 256) {
                k1 = (int32_t)fmd_at(vol8 + e8);
            } else {                   /* under 64's depth it adds linearly, twice as fast, and stops there */
                k1 += (int32_t)((T_FMDV[64] * (uint32_t)e8) >> 13);
                if (k1 > (int32_t)T_FMDV[64]) k1 = (int32_t)T_FMDV[64];
            }
        } else if (ven < 64 * 256) {   /* a cut from the trig, 1/32 of 1VOL a step; on 64's depth, past half of it the
                                        * operator turns over (to its whole depth, inverted, at 0) */
            int32_t c = ((64 * 256 - ven) * (int32_t)(t->menv[0] >> 15)) >> 13;                /* Q15 of 1VOL */
            t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_FMDEC, 64 * 256 - ven), 31);
            int32_t f = 32768 - c;                                               /* Q15, -1 .. 1 */
            int32_t v8 = ((f < 0 && vol8 > 64 * 256 ? 64 * 256 : vol8) * f) >> 15;
            if (v8 >= 64 * 256) {
                k1 = (int32_t)fmd_at(v8);
            } else if (vol8 >= 64 * 256) {
                /* from over 64 the turn comes lower: at 32 steps from 64, at 0 from 127 */
                int32_t h = vol8 - 64 * 256;
                int32_t z = 32 * 256 - (int32_t)mul_sh(h * h, 2113, 26);
                k1 = ((int32_t)T_FMDV[64] * (v8 - z)) >> 13;
                if (k1 > (int32_t)T_FMDV[64]) k1 = (int32_t)T_FMDV[64];
            } else {
                k1 = (int32_t)mul_sh(k1, 2 * f - 32768, 15);
            }
        }
        uint32_t k2 = fmd_at(env < 64 * 256 ? env : 64 * 256);
        if (env >= 65 * 256) {
            k2 = (T_FMDV[64] * (t->menv[2] >> 15)) >> 15;
            t->menv[2] = mulu_hi(t->menv[2], tq_u32(T_FMEC, env - 64 * 256), 31);
        }
        uint32_t kf = tq_u32(T_FMFB, P8(t, P_SYN + 6));
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t m2 = sinp(t->ph[2] + (uint32_t)((t->ms[0] + t->ms[1]) >> 1) * kf);
            t->ms[1] = t->ms[0];
            t->ms[0] = m2;
            uint32_t pm = (uint32_t)sinp(t->ph[1]) * (uint32_t)k1 + (uint32_t)m2 * k2;   /* the low words alone */
            o[i] = (int16_t)(sinp(t->ph[0] + pm) >> 1);
            t->ph[0] += inc;
            t->ph[1] += i1;
            t->ph[2] += i2;
        }
        break;
    }
    case M_FMP: {                      /* 1FRQ 1ENV 2FRQ 2ENV 3FRQ 3ENV TONE TUNE */
        /* after the Monomachine's FM+PAR, measured on its OS (tools/ref/chain_fm26.spec): FM+STAT's carrier, lowpass and
         * laws with three operators side by side, each on the 24 steps; an ENV up to 64 its depth, over 64 the depth of
         * FM+STAT's 2VOL at that value, falling from the trig on 1ENV's time; TONE as FM+STAT's; TUNE +-2 semitones */
        uint32_t inc = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        uint32_t ii[3], kk[3];
        for (int j = 0; j < 3; j++) {
            ii[j] = mulu_hi(inc, T_FMR24[fr24(P7(t, P_SYN + 2 * j))], 16);
            int32_t env = P8(t, P_SYN + 2 * j + 1);
            uint32_t k = tq_u32(T_FMB, env);
            if (env >= 65 * 256) {
                k = mulu_hi(k, t->menv[j] >> 15, 15);
                t->menv[j] = mulu_hi(t->menv[j], tq_u32(T_FMEC, env - 64 * 256), 31);
            }
            kk[j] = k;
        }
        int32_t lp = tq_u16(T_FMLP, P8(t, P_SYN + 6));
        for (int i = 0; i < M2K_SUB; i++) {
            uint32_t pm = 0;
            for (int j = 0; j < 3; j++) {
                int32_t *a = &t->ms[2 * j];
                a[0] += (int32_t)mul_sh(sinp(t->ph[1 + j]) * 256 - a[0], lp, 15);
                a[1] += (int32_t)mul_sh(a[0] - a[1], lp, 15);
                pm += (uint32_t)mul_sh(a[1], (int32_t)kk[j], 8);
                t->ph[1 + j] += ii[j];
            }
            o[i] = (int16_t)(sinp(t->ph[0] + pm) >> 1);
            t->ph[0] += inc;
        }
        break;
    }
    case M_SAW: {                      /* UNIL UNIW UNIX DRFT SUBX SUB1 SUB2 TUNE */
        /* after the Monomachine's SWAVE-SAW, measured on its OS (tools/ref/swave_saw*.spec): a rising saw, free
         * running; the unison pair at -0.42 / +0.43 c a step of UNIW, each as loud as UNIL says; the extended pair at
         * half that distance, UNIL x UNIX; a square an octave down on its own curve; all through one pole of highpass
         * that follows the note (cutoff 1.0 .. 2.6 x f0: the saw's hollow fundamental); then sines an octave and two
         * down. Against GND-SIN's sine the saw stands at 0.158, SUB1 at 0.217, SUB2 at 0.082. DRFT is MONO2K's own. */
        int32_t unil = P8(t, P_SYN + 0), uniw = P8(t, P_SYN + 1), drift = P8(t, P_SYN + 3);   /* Q8 */
        int32_t pq = pitch + (PB8(t, P_SYN + 7) >> 7);                  /* TUNE: +-2 semitones, 3.125 c a step */
        if (drift) {
            if (!t->drng) t->drng = 0x6C8E9CF5u ^ 1u * 0x9E3779B9u;   /* its own: either core, any order */
            t->ms[4] += (((int32_t)(noise_step(&t->drng) >> 20) - 2048) * drift) >> 17;   /* 2^11 by 2^15 */
            t->ms[4] = CLAMP(t->ms[4], -(drift >> 5), drift >> 5);
            pq += t->ms[4] >> 6;
        }
        uint32_t inc[5], inv[5];
        inc[0] = inc_of(pq);
        inc[1] = mulu_hi(inc[0], tq_u32(T_SW1LO, uniw), 24);
        inc[2] = mulu_hi(inc[0], tq_u32(T_SW1HI, uniw), 24);
        inc[3] = mulu_hi(inc[0], tq_u32(T_SW2LO, uniw), 24);
        inc[4] = mulu_hi(inc[0], tq_u32(T_SW2HI, uniw), 24);
        int nv = unil ? 5 : 1;
        for (int k = 0; k < nv; k++) inv[k] = 0xFFFFFFFFu / (inc[k] | 1);
        int32_t g1 = 5166 * unil / (127 * 256), g2 = (g1 * P8(t, P_SYN + 2)) / (127 * 256);   /* (2^13 by 2^15) */
        int32_t gx = (3369 * tq_u16(T_SWSUBX, P8(t, P_SYN + 4))) >> 15;
        int32_t gs1 = 7097 * P8(t, P_SYN + 5) / (127 * 256), gs2 = 2701 * P8(t, P_SYN + 6) / (127 * 256);
        uint32_t ih = inc[0] >> 1, invh = 0xFFFFFFFFu / (ih | 1);
        int32_t a = T_SWHP[CLAMP(pq >> 6, 0, 127)];
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t s = blep_saw(t->ph[0], inc[0], inv[0]) * 5166;
            if (unil) {
                s += (blep_saw(t->ph[1], inc[1], inv[1]) + blep_saw(t->ph[2], inc[2], inv[2])) * g1;
                if (g2) s += (blep_saw(t->ph[3], inc[3], inv[3]) + blep_saw(t->ph[4], inc[4], inv[4])) * g2;
            }
            s >>= 15;                                                     /* rising, a drop at the reset, as the original */
            if (gx) s += ((blep_saw(t->ph[5], ih, invh) - blep_saw(t->ph[5] + 0x80000000u, ih, invh)) * gx) >> 15;
            for (int k = 0; k < nv; k++) t->ph[k] += inc[k];
            /* the highpass: y = a (y + x - x') */
            t->ms[0] = (int32_t)mul_sh(a, t->ms[0] + s - t->ms[1], 15);
            t->ms[1] = s;
            int32_t y = t->ms[0];
            if (gs1) y += (sinp(t->ph[5]) * gs1) >> 15;
            if (gs2) y += (sinp(t->ph[6]) * gs2) >> 15;
            t->ph[5] += ih;
            t->ph[6] += inc[0] >> 2;
            o[i] = (int16_t)sat16(y);
        }
        break;
    }
    case M_PUL: {                      /* UNIL UNIW SUB1 SUB2 PW PWAD PWRS TUNE */
        /* after the Monomachine's SWAVE-PULS, measured on its OS (tools/ref/chain_pul38.spec): a pulse, its voices
         * started together, its duty PW / 128 (a square at 64, silent at 0 and 127), against GND-SIN's sine at 0.105;
         * PWAD sweeps PW on, 5.38 steps a second a step, round and round, PWRS ON starting it again at each trig; a
         * unison pair -+0.211 c a step of UNIW off, each as loud as UNIL says; sines an octave and two down */
        int32_t unil = P8(t, P_SYN + 0), uniw = P8(t, P_SYN + 1);         /* Q8 */
        uint32_t inc[3], inv[3];
        inc[0] = inc_of(pitch + (PB8(t, P_SYN + 7) >> 7));
        inc[1] = mulu_hi(inc[0], tq_u32(T_SW2LO, uniw), 24);            /* SWAV-SAW's extended pair's spread */
        inc[2] = mulu_hi(inc[0], tq_u32(T_SW2HI, uniw), 24);
        int nv = unil ? 3 : 1;
        for (int k = 0; k < nv; k++) inv[k] = 0xFFFFFFFFu / (inc[k] | 1);
        t->ms[4] = (int32_t)(((uint32_t)t->ms[4] + (uint32_t)PK(t, P_SYN + 5, 128)) & 0x7FFFFFu);  /* the sweep, Q16 */
        uint32_t duty = (uint32_t)(((P8(t, P_SYN + 4) << 8) + t->ms[4]) & 0x7FFFFF) << 9;
        if (P7(t, P_SYN + 5)) {        /* swept: back and forth between 4 % and 96 % (the owner: wrapping round, it
                                        * passed through the silent ends, a dropout every sweep "like looping") */
            uint32_t x = (uint32_t)(((P8(t, P_SYN + 4) << 8) + t->ms[4]) & 0x7FFFFF);
            uint32_t tri = x < 0x400000u ? x << 1 : (0x800000u - x) << 1;   /* 0..2^23, no jump where x wraps */
            duty = 0x0A3D70A4u + mulu_hi(tri, 0xEB851EB8u, 23);             /* 4 % + 92 % of the triangle: to 96 % */
        }
        int32_t g1 = PUL_A * unil / (127 * 256);
        int32_t gs1 = PUL_S1 * P8(t, P_SYN + 2) / (127 * 256);              /* (2^15 by 2^15) */
        int32_t gs2 = PUL_S2 * P8(t, P_SYN + 3) / (127 * 256);
        int32_t dc = 32768 - (int32_t)(duty >> 16);
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t s = (blep_saw(t->ph[0], inc[0], inv[0]) - blep_saw(t->ph[0] - duty, inc[0], inv[0]) + dc) * PUL_A;
            if (unil)
                for (int k = 1; k < 3; k++)
                    s += (blep_saw(t->ph[k], inc[k], inv[k]) - blep_saw(t->ph[k] - duty, inc[k], inv[k]) + dc) * g1;
            s >>= 15;
            for (int k = 0; k < nv; k++) t->ph[k] += inc[k];
            if (gs1) s += (sinp(t->ph[5]) * gs1) >> 15;
            if (gs2) s += (sinp(t->ph[6]) * gs2) >> 15;
            t->ph[5] += inc[0] >> 1;
            t->ph[6] += inc[0] >> 2;
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_ENS: {                      /* PCH2 PCH3 PCH4 WAVE PW CHRL CHRW TUNE */
        /* after the Monomachine's SWAVE-ENS, measured on its OS (tools/ref/chain_ens15..20): the root and up to three
         * voices off its interval table (equal tempered, and the just 3/2 4/3 5/4 6/5 beside them), no level shared
         * between them. A voice is two saws an octave under its note, the second PW / 128 of a period on; WAVE fades
         * their sum out and their difference in at 0.63 (weights 1 - 0.37 x and 1 - 1.63 x, x = WAVE / 127): PW 64
         * one saw at the note, WAVE 127 a pulse an octave under. The chorus (tools/ref/chain_ens41.spec): two copies
         * off a half-rate line, each delayed by a sine at 0.2 Hz swinging +-16.8 c, the second a quarter turn on;
         * CHRL their mix (dry 1 - 0.83 x, wet 0.85 x). CHRW sets them apart across the stereo: the left hears
         * (1 + w) / 2 of the first and (1 - w) / 2 of the second, the right the other way round (w = 0.355
         * (CHRW / 127)^1.15, T_ENS_W), so at 0 both hear their mean (mono); out as the mid here and the side (eside) */
        int32_t base = pitch + (PB8(t, P_SYN + 7) >> 7) - 12 * 64;
        int32_t w8 = P8(t, P_SYN + 3);
        int32_t wa = 32768 - (w8 * 12124) / (127 * 256);                   /* Q15 (2^15 by 2^16) */
        int32_t wb = 32768 - (w8 * 53412) / (127 * 256);
        uint32_t off = (uint32_t)P8(t, P_SYN + 4) << 17;
        uint32_t inc[4], inv[4];
        for (int k = 0; k < 4; k++) {
            int32_t iv = k ? T_ENS_PCH[P7(t, P_SYN + k - 1)] : 0;
            inc[k] = iv == ENS_OFF ? 0 : inc_of(base + iv);
            inv[k] = 0xFFFFFFFFu / (inc[k] | 1);
        }
        int32_t chrl = P8(t, P_SYN + 5), chrw = P8(t, P_SYN + 6);                  /* Q8 */
        int32_t dry = 32768 - (chrl * 27197) / (127 * 256), wet = (chrl * 27853) / (127 * 256);    /* Q15 */
        wet = (wet * tq_u16(T_ENS_G, chrw)) >> 15;                                 /* each channel at one copy's level */
        int32_t wside = (wet * tq_u16(T_ENS_W, chrw)) >> 15;                        /* the side's share, Q15 */
        int16_t *cm = ctx->ens;
        int16_t *es = ctx->side;
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t s = 0;
            for (int k = 0; k < 4; k++) {
                if (!inc[k]) continue;
                s += (blep_saw(t->ph[k], inc[k], inv[k]) * wa + blep_saw(t->ph[k] + off, inc[k], inv[k]) * wb) >> 15;
                t->ph[k] += inc[k];
            }
            s = (s * ENS_GAIN) >> 15;
            /* the line runs at half rate, always written (a CHRL turned up finds it full): a pair's mean */
            t->ms[0] += s;
            if (i & 1) { cm[t->ph[5]++ & (ENS_LEN - 1)] = (int16_t)sat16(t->ms[0] >> 1); t->ms[0] = 0; }
            t->ph[4] += ENS_CINC;
            es[i] = 0;
            if (chrl) {
                int32_t y[2];
                for (int c = 0; c < 2; c++) {                                       /* the two taps */
                    int32_t d8 = (2 << 8) + ENS_CDEP + ((ENS_CDEP * sinp(t->ph[4] + ((uint32_t)c << 30))) >> 15);   /* 1.4e9 */
                    uint32_t pos = (t->ph[5] << 8) + ((uint32_t)(i & 1) << 7) - (uint32_t)d8;   /* unsigned: it wraps */
                    uint32_t j = pos >> 8;
                    int32_t f = (int32_t)(pos & 255);
                    y[c] = (cm[j & (ENS_LEN - 1)] * (256 - f) + cm[(j + 1) & (ENS_LEN - 1)] * f) >> 8;
                }
                /* 32-bit products, their sum in 64 bits: the taps 16-bit, wside under 2^14, s under 2^16 by dry's 2^15,
                 * wet under 2^16 */
                es[i] = (int16_t)sat16(((y[0] - y[1]) * wside) >> 16);
                s = (int32_t)(((int64_t)(s * dry) + ((y[0] + y[1]) >> 1) * wet) >> 15);
            }
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_WAV: {                      /* WAVE SCAN STIM SYNC BITS DTUN MIX2 STEP */
        int32_t env = (int32_t)(t->menv[0] >> 15);
        if (P8(t, P_SYN + 2) < 127 * 256) t->menv[0] = mulu_hi(t->menv[0], tq_u32(T_ENV_COEF, P8(t, P_SYN + 2)), 31);
        /* the bank: MONO2K's 32 across WAVE's range (as it always was), or the owner's 64 two values a wave (an even
         * WAVE is one exactly, an odd one between two) */
        int big = 0, last = big ? 63 : 31;
        const int16_t *bank = big ? T_WAVES : T_WAVES;
        int32_t scan = (PB8(t, P_SYN + 1) * 2 * env) >> 15;
        int32_t pos = big ? (P8(t, P_SYN + 0) >> 1) + scan * 63 / 128
                          : (P8(t, P_SYN + 0) * 31) / 127 + scan * 31 / 128;      /* Q8 wave index */
        pos = CLAMP(pos, 0, last * 256);
        const int16_t *wa = &bank[(pos >> 8) * 256], *wb = &bank[CLAMP((pos >> 8) + 1, 0, last) * 256];
        /* a cycle's mean, out at playback for the owner's 64 (up to -29 % of the peak: a step at every trig, 13-17 dB
         * more under 60 Hz there, measured), and the gain that keeps a cycle so in 16 bits (four waves, to 32000); the
         * waves keep theirs, MONO2K's 32 play as they always have */
        int32_t dca = big ? 0 : 0, dcb = big ? 0 : 0;
        int32_t ga = big ? 16384 : 16384, gb = big ? 16384 : 16384;
        int32_t dc = dca + (((dcb - dca) * (pos & 255)) >> 8), g = ga + (((gb - ga) * (pos & 255)) >> 8);
        int32_t wf = pos & 255;
        uint32_t inc = inc_of(pitch);
        uint32_t sinc = mulu_hi(inc, 256 + (uint32_t)PK(t, P_SYN + 3, 14), 8);
        uint32_t inc2 = inc_of(pitch + (PB8(t, P_SYN + 5) >> 5));
        int bits = 16 - (P7(t, P_SYN + 4) * 14 >> 7);                      /* (bits and STEP are steps) */
        int32_t mix2 = tq_u16(T_VOL, P8(t, P_SYN + 6));
        int stp = P7(t, P_SYN + 7) * 6 >> 7;   /* 0: smooth .. 5: 8 steps per cycle */
        uint32_t qmask = stp ? ~((1u << (24 + stp)) - 1) : 0xFFFFFFFFu;
        for (int i = 0; i < M2K_SUB; i++) {
            uint32_t pm = t->ph[2];
            t->ph[2] += inc;
            if (t->ph[2] < pm) t->ph[0] = 0;           /* hard sync to the master */
            uint32_t p = t->ph[0] & qmask;
            int32_t j = (int32_t)(p >> 24), f = stp ? 0 : (int32_t)((p >> 16) & 255);
            int32_t a = wa[j] + (((wa[(j + 1) & 255] - wa[j]) * f) >> 8);
            int32_t b = wb[j] + (((wb[(j + 1) & 255] - wb[j]) * f) >> 8);
            int32_t s = a + (((b - a) * wf) >> 8);
            s = ((s - dc) * g) >> 14;  /* the owner's waves play without their DC: no thump at a trig (wave_check) */
            if (mix2) {
                uint32_t q = t->ph[1] & qmask;
                int32_t j2 = (int32_t)(q >> 24);
                s += ((((wa[j2] - dca) * ga) >> 14) * mix2) >> 15;
                s = (s * 3) >> 2;
            }
            t->ph[0] += sinc;
            t->ph[1] += inc2;
            if (bits < 16) s = (s >> (16 - bits)) * (1 << (16 - bits));     /* a multiply: no left shift of a negative */
            o[i] = (int16_t)sat16(s);
        }
        break;
    }
    case M_VOX: {                      /* VOC1 VOC2 V-SW VOIC CONS CLEN CVOL TUNE */
        /* after the Monomachine's VO-6, measured on its OS (gen_tables VO_*): a cascade formant voice. An impulse a
         * period (the first difference of a band-limited saw: a flat spectrum, its level the same at any pitch) and
         * white noise, crossfaded by VOIC; a 188 Hz high-pass; four resonators in series, two-pole low-passes unity at
         * DC: F1 on VOC1, F2 on VOC2, F3 2495 Hz, F4 3527 Hz. Its pitch in whole hertz, rounded down, as the
         * Monomachine's (TUNE +-2 semitones). Then a compressor, as the Monomachine's level says (its loudness over 117
         * vowels is the cascade's at a tenth of the dB, 10:1, residual 0.9 dB): the cascade's mean square followed
         * (25 ms), the gain down at once and up at most 0.23 dB a ms, from the same low gain at a fresh trig (the
         * Monomachine's fade-in, straight in dB, 35 dB at C3 and longer where its gain is higher), MONO2K's 4 x as fast
         * (VO_UPT); a legato trig keeps the gain, its vowel gliding (VO_GL). CONS CLEN CVOL and V-SW's switch: still to
         * come (their knobs kept) */
        uint32_t hz = mulu_hi(inc_of(pitch + (PB8(t, P_SYN + 7) >> 7)), M2K_SR, 32);
        if (hz < 8) hz = 8;
        uint32_t inc = (uint32_t)mul64_sh((int64_t)VO_INC_Q16, (int32_t)hz, 16), inv = 0xFFFFFFFFu / inc;
        int32_t sg = (int32_t)iexp2_q16((ilog2_q8(130) - ilog2_q8(hz)) >> 1);      /* Q16: sqrt(130 / hz) */
        int32_t v1 = P8(t, P_SYN + 0), v2 = P8(t, P_SYN + 1), vc = P8(t, P_SYN + 3);   /* Q8: the vowels glide */
        if (t->vo_gl) {                /* a legato trig: from the last vowel to this one, straight */
            int32_t k = VO_GL + 1 - t->vo_gl--;
            v1 = t->vo_f[0] + (((v1 - t->vo_f[0]) * k) >> VO_GLS);          /* 2^15 by 2^5 */
            v2 = t->vo_f[1] + (((v2 - t->vo_f[1]) * k) >> VO_GLS);
        }
        t->vo_v[0] = v1;
        t->vo_v[1] = v2;
        zsvf_set(&t->vo[0], tq_u32(T_VO_G1, v1), tq_u32(T_VO_K1, v1));
        zsvf_set(&t->vo[1], tq_u32(T_VO_G2, v2), tq_u32(T_VO_K2, v2));
        zsvf_set(&t->vo[2], T_VO_GK34[0], T_VO_GK34[1]);
        zsvf_set(&t->vo[3], T_VO_GK34[2], T_VO_GK34[3]);
        t->vohp.G = VO_HP_G;
        int32_t gv = (int32_t)mul_sh(tq_u16(T_VO_GV, vc), sg, 16), gn = (tq_u16(T_VO_GN, vc) * VO_NZ) >> 12;
        /* the compressor: its target from the cascade's level so far, the gain to it at once down, slewed up */
        int32_t lv = (ilog2_q8((uint32_t)((t->vo_pw >> 16) | 1)) + 16 * 256) >> 1;  /* the rms, Q8 log2 */
        int32_t gt = ((VO_T - lv) * (VO_R - 1) * 16) / VO_R;                       /* Q12, 10:1 over everything */
        int32_t up = t->vo_in ? VO_UPT : VO_UP;
        t->vo_g = gt < t->vo_g ? gt : t->vo_g + up < gt ? t->vo_g + up : gt;
        if (t->vo_g == gt) t->vo_in = 0;   /* its level reached: the compressor's own pace from here */
        uint32_t cg = iexp2_q16(t->vo_g >> 4);                                     /* Q16 */
        int64_t pw = 0;
        for (int i = 0; i < M2K_SUB; i++) {
            int32_t sw = blep_saw(t->ph[0], inc, inv);
            t->ph[0] += inc;
            int32_t im = sw - t->ms[0];                /* an impulse a period, band-limited */
            t->ms[0] = sw;
            int32_t nz = (int32_t)noise_step(&t->lfsr) >> 16;
            int32_t x = (int32_t)mul_sh(im, gv, 15) + ((nz * gn) >> 15);   /* the noise 16-bit, gn under 2^13 */
            x -= zop_lp(&t->vohp, x);
            int32_t y;
            zsvf_tick(&t->vo[0], x, &y, 0, 0);
            zsvf_tick(&t->vo[1], y, &y, 0, 0);
            zsvf_tick(&t->vo[2], y, &y, 0, 0);
            zsvf_tick(&t->vo[3], y, &y, 0, 0);
            pw += mul_sh(y, y, 0);
            o[i] = (int16_t)sat16((int32_t)mul_sh(y, (int32_t)cg, 16));
        }
        t->vo_pw = t->vo_pw ? t->vo_pw + mul64_sh((pw >> 4) - t->vo_pw, VO_DET, 15) : (pw >> 4) | 1;   /* followed */
        break;
    }
default:memset(o,0,32);}}
unsigned m2k_synth_size(void){return sizeof(synth_context);}
void m2k_synth_reset(void* p){synth_context* c=p;memset(c,0,sizeof *c);c->track.lfsr=0x2000;c->track.lfsr2=0x12345678;c->track.drng=0x2000;}
void m2k_synth_controls(void* p,const uint8_t* values){memcpy(((synth_context*)p)->track.eff,values,8);}
/* Hundredths of a step on top, through what upstream uses for its LFOs. */
void m2k_synth_fine(void* p,const uint8_t* hundredths){int32_t* mod=((synth_context*)p)->track.mod;for(int i=0;i<8;i++)mod[i]=hundredths[i]*256/100;}
void m2k_synth_trig(void* p,int m){mach_trig(&((synth_context*)p)->track,m);}
void m2k_synth_block(void* p,int m,int note,int16_t* out){block(p,m,note*64,out);}

void m2k_synth_external(void* p,int note){((synth_context*)p)->external_pitch=note*64;}
