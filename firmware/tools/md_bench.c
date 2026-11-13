/* SPDX-License-Identifier: MIT
 * md_bench.c - offline capacity harness for the wrapped drum voices.
 *
 * Mirrors the signal-path experiment in firmware/requirements.md: N simultaneous voices,
 * two filters and drive per voice, per-voice sends into a shared delay and
 * reverb, then master drive and compression. The point is to stress the voice
 * wrappers and the per-track chain under dense parameter traffic, not to be a
 * finished signal path.
 *
 * It reports deadline misses against a wall-clock budget for the requested
 * host block size. Desktop numbers are NOT Pi numbers: the same binary is meant
 * to be built and run on the Pi for the real measurement. See
 * firmware/docs/pi-measurement.md.
 *
 * Usage: md_bench --voices 16 --block 64 --seconds 60 [--rate 44100]
 *                 [--locks-per-step 4] [--steps-per-voice-second 8]
 *                 [--replace-every 64] [--seed 1]
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "md_voice_instance.h"
#include "md_voice_registry.h"

#define MAX_VOICES 24
#define MAX_CONTROLS MD_VOICE_MAX_CONTROLS

/* --- Minimal one-pole/biquad filters and a soft-clipping drive. ----------- */
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } biquad;
typedef struct { float c; float z; } onepole;

static void biquad_lowpass(biquad *q, float fc, float sr)
{
    const float w = 2.0f * 3.14159265358979f * fc / sr;
    const float c = cosf(w), s = sinf(w), alpha = s * 0.70710678f;
    const float a0 = 1.0f + alpha;
    q->b0 = (1.0f - c) * 0.5f / a0;
    q->b1 = (1.0f - c) / a0;
    q->b2 = q->b0;
    q->a1 = -2.0f * c / a0;
    q->a2 = (1.0f - alpha) / a0;
}

static void biquad_highpass(biquad *q, float fc, float sr)
{
    const float w = 2.0f * 3.14159265358979f * fc / sr;
    const float c = cosf(w), s = sinf(w), alpha = s * 0.70710678f;
    const float a0 = 1.0f + alpha;
    q->b0 = (1.0f + c) * 0.5f / a0;
    q->b1 = -(1.0f + c) / a0;
    q->b2 = q->b0;
    q->a1 = -2.0f * c / a0;
    q->a2 = (1.0f - alpha) / a0;
}

static inline float biquad_step(biquad *q, float x)
{
    const float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static inline float soft_clip(float x)
{
    /* Cubic saturator; cheap and bounded, adequate for a load test. */
    if (x <= -1.5f) return -0.75f;
    if (x >= 1.5f) return 0.75f;
    return x - (4.0f / 27.0f) * x * x * x;
}

typedef struct {
    void *state;
    const md_voice_entry *entry;
    unsigned char base[MAX_CONTROLS];
    biquad f1, f2;
    float drive;
    float send_delay, send_reverb;
    float level;
    int active;
} track;

typedef struct {
    float *buf;         /* delay line */
    int len, w;
    float feedback, mix;
    onepole damp;
} delay_bus;

typedef struct {
    float *buf;
    int len, w;
    float decay, mix;
} reverb_bus;

/* --- Simple deterministic RNG so runs are reproducible. ------------------- */
static uint32_t rng_state = 1;
static uint32_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
static float rng_float(void) { return (float)(rng_next() >> 8) / (float)(1u << 24); }

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
    int voices = 16, block = 64, locks = 4, stepsPerVoiceSec = 8, replaceEvery = 64;
    int seed = 1;
    double seconds = 60.0;
    int rate = 44100;

    for (int i = 1; i < argc; ++i) {
#define ARG(name, var, conv) if (!strcmp(argv[i], name) && i + 1 < argc) { var = conv(argv[++i]); continue; }
        ARG("--voices", voices, atoi)
        ARG("--block", block, atoi)
        ARG("--seconds", seconds, atof)
        ARG("--rate", rate, atoi)
        ARG("--locks-per-step", locks, atoi)
        ARG("--steps-per-voice-second", stepsPerVoiceSec, atoi)
        ARG("--replace-every", replaceEvery, atoi)
        ARG("--seed", seed, atoi)
#undef ARG
        if (!strcmp(argv[i], "--help")) {
            printf("see header of firmware/tools/md_bench.c\n");
            return 0;
        }
        fprintf(stderr, "unknown argument: %s\n", argv[i]);
        return 2;
    }
    if (voices < 1 || voices > MAX_VOICES) {
        fprintf(stderr, "--voices must be 1..%d\n", MAX_VOICES);
        return 2;
    }
    if (block < 1 || block > 4096) { fprintf(stderr, "bad --block\n"); return 2; }
    if (rate != 44100) {
        fprintf(stderr,
                "the md_voice ABI is defined at 44100 Hz; %d Hz is unsupported\n",
                rate);
        return 2;
    }
    rng_state = (uint32_t)seed ? (uint32_t)seed : 1u;

    unsigned nreg = 0;
    const md_voice_entry *reg = md_voice_registry(&nreg);
    if (!nreg) { fprintf(stderr, "no buildable voices\n"); return 1; }

    track tr[MAX_VOICES];
    memset(tr, 0, sizeof tr);
    for (int i = 0; i < voices; ++i) {
        tr[i].entry = &reg[(unsigned)i % nreg];
        tr[i].state = malloc(md_voice_instance_footprint(tr[i].entry));
        if (!tr[i].state) { perror("malloc voice"); return 1; }
        md_voice_instance_init(tr[i].state, tr[i].entry);
        for (unsigned c = 0; c < MAX_CONTROLS; ++c) tr[i].base[c] = 64;
        biquad_lowpass(&tr[i].f1, 7000.0f + 200.0f * (float)i, (float)rate);
        biquad_highpass(&tr[i].f2, 40.0f, (float)rate);
        tr[i].drive = 1.0f + 0.05f * (float)(i % 5);
        tr[i].send_delay = 0.15f;
        tr[i].send_reverb = 0.10f;
        tr[i].level = 0.6f;
    }

    delay_bus dl; memset(&dl, 0, sizeof dl);
    dl.len = rate / 2; dl.feedback = 0.45f; dl.mix = 0.8f;
    dl.buf = calloc((size_t)dl.len, sizeof(float));
    reverb_bus rv; memset(&rv, 0, sizeof rv);
    rv.len = (int)(rate * 0.9); rv.decay = 0.72f; rv.mix = 0.8f;
    rv.buf = calloc((size_t)rv.len, sizeof(float));
    if (!dl.buf || !rv.buf) { perror("calloc fx"); return 1; }

    float *mix = calloc((size_t)block, sizeof(float));
    float *dry = calloc((size_t)block, sizeof(float));
    float *delayIn = calloc((size_t)block, sizeof(float));
    float *reverbIn = calloc((size_t)block, sizeof(float));
    if (!mix || !dry || !delayIn || !reverbIn) { perror("calloc bus"); return 1; }

    const double totalSeconds = seconds;
    const long totalBlocks = (long)(totalSeconds * (double)rate / (double)block);
    const long stepBlocks = (long)((double)rate / (double)block / (double)stepsPerVoiceSec);
    const long blocksPerVoiceStep = stepBlocks > 0 ? stepBlocks : 1;

    double worstBlock = 0.0, sumBlock = 0.0;
    long misses = 0;
    long triggers = 0, updates = 0, replacements = 0;
    double peak = 0.0;

    const double start = now_seconds();
    for (long b = 0; b < totalBlocks; ++b) {
        const double t0 = now_seconds();
        memset(mix, 0, (size_t)block * sizeof(float));
        memset(delayIn, 0, (size_t)block * sizeof(float));
        memset(reverbIn, 0, (size_t)block * sizeof(float));

        const int isStep = (b % blocksPerVoiceStep) == 0;
        for (int v = 0; v < voices; ++v) {
            track *t = &tr[v];
            /* Per-track chain: voice -> filter1 -> filter2 -> drive -> amp. */
            md_voice_instance_render(t->state, dry, (unsigned)block);
            for (int i = 0; i < block; ++i) {
                float x = biquad_step(&t->f1, dry[i]);
                x = biquad_step(&t->f2, x);
                x = soft_clip(x * t->drive);
                /* Amp precedes the sends, so tails outlive the dry voice. */
                x *= t->level;
                mix[i] += x;
                delayIn[i] += x * t->send_delay;
                reverbIn[i] += x * t->send_reverb;
            }
            if (isStep) {
                /* Dense parameter traffic: base values plus p-lock-like churn. */
                for (int k = 0; k < locks; ++k) {
                    const unsigned ci = (unsigned)(rng_next() % MAX_CONTROLS);
                    const unsigned cv = (unsigned)(rng_next() % 128u);
                    md_voice_instance_set_control(t->state, ci, cv);
                    ++updates;
                }
                if ((rng_next() & 3u) != 0u) {
                    md_voice_instance_trigger(t->state);
                    ++triggers;
                }
                /* Occasionally replace the machine on a track. */
                if (replaceEvery > 0 && (b % (blocksPerVoiceStep * (long)replaceEvery)) == 0) {
                    md_voice_instance_reset(t->state);
                    for (unsigned c = 0; c < MAX_CONTROLS; ++c) {
                        if (c < t->entry->voice->control_count)
                            md_voice_instance_set_control(t->state, c, t->base[c]);
                    }
                    ++replacements;
                }
            }
        }

        /* Shared delay + reverb, then master drive and a simple compressor.
         * Separate passes keep the inner loops readable; all of it is load. */
        for (int i = 0; i < block; ++i) {
            const float in = delayIn[i];
            const float rd = dl.buf[dl.w];
            dl.damp.z += 0.35f * (rd - dl.damp.z);
            dl.buf[dl.w] = in + dl.damp.z * dl.feedback;
            if (++dl.w >= dl.len) dl.w = 0;
            mix[i] += rd * dl.mix;
        }
        for (int i = 0; i < block; ++i) {
            const float in = reverbIn[i];
            const float rr = rv.buf[rv.w];
            rv.buf[rv.w] = in + rr * rv.decay;
            if (++rv.w >= rv.len) rv.w = 0;
            mix[i] += rr * rv.mix;
        }
        float comp = 0.0f;
        for (int i = 0; i < block; ++i) {
            float x = soft_clip(mix[i] * 1.4f);
            const float a = fabsf(x);
            comp = a > comp ? a : comp;
            mix[i] = x;
            if (a > peak) peak = a;
        }
        (void)comp;

        const double t1 = now_seconds();
        const double dt = t1 - t0;
        sumBlock += dt;
        if (dt > worstBlock) worstBlock = dt;
        const double budget = (double)block / (double)rate;
        if (dt > budget) ++misses;
    }
    const double elapsed = now_seconds() - start;
    const double audioSeconds = (double)totalBlocks * (double)block / (double)rate;

    printf("md_bench\n");
    printf("  voices              %d\n", voices);
    printf("  host block          %d frames (%.3f ms)\n", block,
           1000.0 * (double)block / (double)rate);
    printf("  rate                %d Hz\n", rate);
    printf("  audio rendered      %.3f s in %.3f s wall\n", audioSeconds, elapsed);
    printf("  realtime factor     %.3fx\n", audioSeconds / (elapsed > 0 ? elapsed : 1e-9));
    printf("  triggers            %ld\n", triggers);
    printf("  control updates     %ld\n", updates);
    printf("  voice replacements  %ld\n", replacements);
    printf("  mean block time     %.4f ms\n", 1000.0 * sumBlock / (double)totalBlocks);
    printf("  worst block time    %.4f ms\n", 1000.0 * worstBlock);
    printf("  deadline misses     %ld / %ld (%.3f%%)\n", misses, totalBlocks,
           100.0 * (double)misses / (double)totalBlocks);
    printf("  output peak         %.4f\n", peak);

    for (int i = 0; i < voices; ++i) free(tr[i].state);
    free(dl.buf); free(rv.buf); free(mix); free(dry);
    free(delayIn); free(reverbIn);
    return misses == 0 ? 0 : 1;
}
