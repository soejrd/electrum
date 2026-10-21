/* SPDX-License-Identifier: MIT
 * md_lock_test.c - per-hit parameter-lock latch, exact engine-state checks.
 *
 * Drives md_voice_instance exactly as the UGen does (base knobs through the
 * ordinary smoothed path, per-hit locks through md_voice_instance_latch_controls
 * immediately before the trigger) and checks the control values the voice
 * actually holds at each trigger sample. No pattern data is trusted here: the
 * assertion reads the voice's own md_control_clock.
 *
 * Also checks that a lock on hit N leaves hit N-1 bit-identical, for both
 * voices and several step lengths (tempos).
 *
 * Build/run via `make lock-test` or the command in firmware/tests/README.md.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "md_voice_instance.h"
#include "md_voice_registry.h"

#define SR 44100
#define MAX_STEPS 32
#define WINDOW 4096

typedef struct { const md_voice_entry *entry; void *aligned;
                 unsigned char last[MD_VOICE_MAX_CONTROLS]; unsigned primed; } hdr;

/* The registry records the clock offset; this mirrors the adapter's accessor. */
static md_control_clock *clock_of(void *memory)
{
    hdr *h = (hdr *)memory;
    if (!h->entry) return 0;
    return (md_control_clock *)((unsigned char *)h->aligned + h->entry->clock_offset);
}

static int failures;

static void check(const char *name, int ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}

/* One track: base knob, a per-step lock mask/values, step length and count. */
typedef struct {
    unsigned base, mask[MAX_STEPS];
    unsigned char locks[MAX_STEPS][MD_VOICE_MAX_CONTROLS];
    int trig[MAX_STEPS];
    int steps;
    long step_samples;
} scenario;

static void render_seq(const md_voice_entry *entry, const scenario *sc,
                       int control, float *out, long total,
                       unsigned *observed)
{
    void *m = malloc(md_voice_instance_footprint(entry));
    md_voice_instance_init(m, entry);
    md_voice_instance_set_control(m, control, sc->base);

    float buf[64];
    long pos = 0;
    int next = 0;
    while (pos < total) {
        /* Step 0 fires after a full step of base settling, exactly as the
         * sequencer does: base is primed at start, the clock ticks, then the
         * first hit arrives. */
        long until = (long)(next + 1) * sc->step_samples;
        if (until > total) until = total;
        if (until > pos) {
            long n = until - pos;
            if (n > 64) n = 64;
            md_voice_instance_render(m, buf, (unsigned)n);
            if (out) memcpy(out + pos, buf, sizeof(float) * (size_t)n);
            pos += n;
            continue;
        }
        /* At a step boundary: apply this hit's lock (or the base-only restore
         * for an unlocked hit), observe the voice's own clock, then trigger.
         * This is exactly the order the UGen uses before mdVoiceRender. */
        {
            unsigned char base[MD_VOICE_MAX_CONTROLS];
            for (unsigned i = 0; i < MD_VOICE_MAX_CONTROLS; ++i)
                base[i] = (unsigned char)sc->base;
            md_voice_instance_latch_controls(m, sc->mask[next],
                                             sc->mask[next] ? sc->locks[next] : 0,
                                             base);
        }
        if (sc->trig[next]) {
            observed[next] = (unsigned)lroundf(clock_of(m)->current[control]);
            md_voice_instance_trigger(m);
        }
        ++next;
    }
    free(m);
}

/* Expectation per triggered hit. */
enum { EXPECT_ANY = -1 };          /* ordinary smoothing: not asserted exactly */

static void run_case(const char *suffix, int control, const char *label,
                     const scenario *sc, const unsigned *expect)
{
    char name[192];
    const md_voice_entry *entry = md_voice_entry_for_suffix(suffix);
    unsigned observed[MAX_STEPS];
    long total = (long)sc->steps * sc->step_samples + WINDOW;
    float *out = malloc(sizeof(float) * (size_t)total);
    if (!entry) { printf("FAIL %s: no voice\n", suffix); ++failures; free(out); return; }

    memset(observed, 0xff, sizeof observed);
    render_seq(entry, sc, control, out, total, observed);
    for (int i = 0; i < sc->steps; ++i) {
        if (!sc->trig[i]) continue;
        if (expect[i] == (unsigned)EXPECT_ANY) {
            /* Ordinary smoothed value: no exact-latch claim. Still require a
             * value inside the knob range so a broken clock cannot pass. */
            snprintf(name, sizeof name,
                     "%s %s: hit %d ordinary value in range (%u)",
                     suffix, label, i, observed[i]);
            check(name, observed[i] <= 127u);
            continue;
        }
        snprintf(name, sizeof name, "%s %s: hit %d receives %u (want %u)",
                 suffix, label, i, observed[i], expect[i]);
        check(name, observed[i] == expect[i]);
    }
    free(out);
}

/* Bit-exact "preceding hit unchanged": same sequence, one lock toggled at a
 * later hit. Everything before that hit must be identical. */
static void run_preceding_unchanged(const char *suffix, int control,
                                    const char *label, scenario sc, int locked_step)
{
    char name[192];
    const md_voice_entry *entry = md_voice_entry_for_suffix(suffix);
    if (!entry) return;
    scenario a = sc, b = sc;
    b.mask[locked_step] = 1u << (unsigned)control;
    unsigned obs_a[MAX_STEPS], obs_b[MAX_STEPS];
    long total = (long)sc.steps * sc.step_samples + WINDOW;
    float *oa = malloc(sizeof(float) * (size_t)total);
    float *ob = malloc(sizeof(float) * (size_t)total);
    render_seq(entry, &a, control, oa, total, obs_a);
    render_seq(entry, &b, control, ob, total, obs_b);
    long upto = (long)locked_step * sc.step_samples;
    int same = memcmp(oa, ob, sizeof(float) * (size_t)upto) == 0;
    snprintf(name, sizeof name,
             "%s %s: hits before the locked step are bit-identical", suffix, label);
    check(name, same);
    free(oa); free(ob);
}

int main(void)
{
    /* Step lengths for 120, 90 and 160 BPM sixteenths. */
    const struct { int bpm; long samples; } tempos[] = {
        { 120, (long)lround(60.0 / 120.0 / 4.0 * SR) },
        { 90,  (long)lround(60.0 / 90.0 / 4.0 * SR) },
        { 160, (long)lround(60.0 / 160.0 / 4.0 * SR) },
    };
    const char *voices[2] = { "EFM_BD", "TRX_SD" };

    for (int v = 0; v < 2; ++v) {
        for (int t = 0; t < 3; ++t) {
            char label[64];
            snprintf(label, sizeof label, "%d BPM", tempos[t].bpm);

            /* Alternating locked/unlocked, consecutive locks, first hit. */
            scenario sc;
            unsigned expect[MAX_STEPS];
            memset(&sc, 0, sizeof sc);
            memset(expect, 0, sizeof expect);
            sc.base = 64;
            sc.steps = 6;
            sc.step_samples = tempos[t].samples;
            /* hit0 first hit locked, hit1 unlocked, hits2/3 consecutive locks */
            sc.mask[0] = sc.mask[2] = sc.mask[3] = 1u << 0u;
            sc.locks[0][0] = 100; sc.locks[2][0] = 30; sc.locks[3][0] = 120;
            for (int i = 0; i < sc.steps; ++i) sc.trig[i] = 1;
            expect[0] = 100; expect[1] = 64; expect[2] = 30;
            expect[3] = 120; expect[4] = 64; expect[5] = 64;
            run_case(voices[v], 0, label, &sc, expect);

            run_preceding_unchanged(voices[v], 0, label, sc, 2);

            /* Same for decay. */
            memset(&sc, 0, sizeof sc);
            memset(expect, 0, sizeof expect);
            sc.base = 80; sc.steps = 5; sc.step_samples = tempos[t].samples;
            sc.mask[1] = sc.mask[2] = 1u << 1u;
            sc.locks[1][1] = 20; sc.locks[2][1] = 110;
            for (int i = 0; i < sc.steps; ++i) sc.trig[i] = 1;
            /* hit 0 is unlocked with no prior latch: ordinary smoothing. */
            expect[0] = (unsigned)EXPECT_ANY;
            expect[1] = 20; expect[2] = 110;
            expect[3] = 80; expect[4] = 80;
            run_case(voices[v], 1, label, &sc, expect);
            run_preceding_unchanged(voices[v], 1, label, sc, 2);
        }

        /* Loop wrap: a lock on the last step must not leak into step 0, and a
         * lock on step 0 must not leak back. */
        scenario sc;
        unsigned expect[MAX_STEPS];
        memset(&sc, 0, sizeof sc);
        memset(expect, 0, sizeof expect);
        sc.base = 64; sc.steps = 4; sc.step_samples = tempos[0].samples;
        sc.mask[3] = 1u << 0u; sc.locks[3][0] = 20;
        /* Two cycles: the wrapped step 0 must restore base after step 3's lock,
         * and step 3 must lock again. */
        sc.steps = 8;
        sc.mask[7] = 1u << 0u; sc.locks[7][0] = 20;
        for (int i = 0; i < sc.steps; ++i) sc.trig[i] = 1;
        expect[0] = (unsigned)EXPECT_ANY;
        expect[1] = (unsigned)EXPECT_ANY;
        expect[2] = (unsigned)EXPECT_ANY;
        expect[3] = 20;
        expect[4] = 64;      /* wrapped step 0: exact restore of step 3's lock */
        expect[5] = (unsigned)EXPECT_ANY;
        expect[6] = (unsigned)EXPECT_ANY;
        expect[7] = 20;      /* second cycle locks again */
        run_case(voices[v], 0, "loop wrap", &sc, expect);
    }

    /* A latch never writes a control outside its mask. */
    {
        const md_voice_entry *e = md_voice_entry_for_suffix("EFM_BD");
        void *m = malloc(md_voice_instance_footprint(e));
        md_voice_instance_init(m, e);
        md_voice_instance_set_control(m, 0, 50);
        md_voice_instance_set_control(m, 1, 70);
        /* let the ordinary path settle so current[] reflects the knobs */
        { float b[64]; for (int i = 0; i < 600; ++i) md_voice_instance_render(m, b, 32); }
        unsigned char v[8] = { 0 };
        v[0] = 100; v[1] = 10;
        unsigned char base[MD_VOICE_MAX_CONTROLS];
        for (unsigned i = 0; i < MD_VOICE_MAX_CONTROLS; ++i) base[i] = 64;
        md_voice_instance_latch_controls(m, 1u << 0u, v, base);
        md_control_clock *c = clock_of(m);
        check("latch: masked control latched", c->current[0] == 100.0f);
        check("latch: unmasked control untouched",
              fabsf(c->current[1] - 70.0f) < 0.01f);
        check("latch: base target untouched for unmasked",
              c->target[1] == 70.0f);
        free(m);
    }

    printf("\nmd_lock_test: %s\n", failures ? "FAIL" : "ALL PASS");
    return failures ? 1 : 0;
}
