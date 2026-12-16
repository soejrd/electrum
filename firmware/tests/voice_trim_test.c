/* Trimmed voices (MD_VOICE_TRIM=1, reference/machines/common/md_sleep.h) against the
 * same voices as built for the desktop. Trimming is allowed to change samples, not
 * the sound: with random knobs, every hit louder than -80 dB rms must keep its loudness
 * within 0.5 dB and its low/mid/high balance within 2 dB (3 dB for a band more than
 * 10 dB below the hit's loudest; bands within 30 dB of it count; noise alone moves a
 * band by about 1.5 dB). EFM-BD's feedback FM is chaotic at some knobs: the exact voice
 * itself moves by up to 2.6 dB when its start phase is nudged by 1e-12, so it gets 3 dB.
 * EFM-CY (three operators) and the PI metals (no first body filter) are trimmed so as
 * to sound different, by the owner's choice: they only have to stay within 1.5 dB
 * (EFM-CY) or 6 dB with bands within 16 dB (metals), as a guard against breakage. */
#include "md_voice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TRIMMED(X) X(trx_oh) X(trx_cy) X(trx_b2) X(efm_bd) X(efm_cy) \
    X(pi_bd) X(pi_sd) X(pi_mt) X(pi_ml) X(pi_rs) X(pi_rc) X(pi_cc) X(pi_hh)
#define DECLARE(v) extern const md_voice md_voice_##v, md_voice_##v##_trim;
TRIMMED(DECLARE)
#define PAIR(v) { &md_voice_##v, &md_voice_##v##_trim },
static const struct { const md_voice *exact, *trim; } pairs[] = { TRIMMED(PAIR) };
static unsigned seed = 2463534242u;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

enum { HIT = 22050, HITS = 10 };
/* Energy below ~300 Hz, ~300 Hz..3 kHz and above ~3 kHz (one-pole splits). */
static void bands(const float *x, unsigned n, double e[3])
{
    const float a = 0.042f, b = 0.35f; /* 300 Hz, 3 kHz at 44.1 kHz */
    float lo = 0, mid = 0;
    e[0] = e[1] = e[2] = 0;
    for (unsigned i = 0; i < n; ++i) {
        lo += a * (x[i] - lo); mid += b * (x[i] - mid);
        const float l = lo, m = mid - lo, h = x[i] - mid;
        e[0] += (double)l * l; e[1] += (double)m * m; e[2] += (double)h * h;
    }
}
static double db(double a, double b) { return 10.0 * log10((b + 1e-30) / (a + 1e-30)); }

int main(void)
{
    int bad = 0;
    static float x[HIT], y[HIT];
    for (unsigned p = 0; p < sizeof pairs / sizeof pairs[0]; ++p) {
        const md_voice *a = pairs[p].exact, *b = pairs[p].trim;
        void *s = calloc(1, a->state_bytes), *t = calloc(1, b->state_bytes);
        double loud = 0, balance = 0;
        for (int run = 0; run < 8; ++run) {
            a->init(s); b->init(t);
            for (unsigned c = 0; c < a->control_count; ++c) {
                const unsigned v = rnd() % 128;
                a->set_control(s, c, v); b->set_control(t, c, v);
            }
            for (int hit = 0; hit < HITS; ++hit) {
                if (hit == HITS - 1) /* a hit after three seconds of rest */
                    for (int r = 0; r < 6; ++r) { a->render(s, x, HIT); b->render(t, y, HIT); }
                a->trigger(s); b->trigger(t);
                for (unsigned i = 0; i < HIT; i += 37) {
                    const unsigned n = HIT - i < 37 ? HIT - i : 37;
                    a->render(s, x + i, n); b->render(t, y + i, n);
                }
                double ea[3], eb[3];
                bands(x, HIT, ea); bands(y, HIT, eb);
                const double ta = ea[0] + ea[1] + ea[2], tb = eb[0] + eb[1] + eb[2];
                if (ta < HIT * 1e-8) continue; /* hits below -80 dB rms: (almost) silence */
                if (getenv("TRIM_DEBUG") && fabs(db(ta, tb)) > 0.5) printf("  %s run %d hit %d: %.1f dB rms, %+.2f dB\n", a->name, run, hit, 10 * log10(ta / HIT), db(ta, tb));
                loud = fmax(loud, fabs(db(ta, tb)));
                const double top = fmax(ea[0], fmax(ea[1], ea[2]));
                for (int k = 0; k < 3; ++k) if (ea[k] > top * 1e-3) {
                    /* in units of the allowed 2 dB: a weak band may move 3 dB */
                    const double off = fabs(db(ea[k], eb[k])) * (ea[k] > top * 0.1 ? 1.0 : 2.0 / 3.0);
                    if (getenv("TRIM_DEBUG") && off > 2.0) printf("  %s run %d hit %d: band %d %+.2f dB (%.1f dB below the top)\n", a->name, run, hit, k, db(ea[k], eb[k]), db(ea[k], top));
                    balance = fmax(balance, off);
                }
            }
        }
        const int metal = !strcmp(a->name, "PI-HH") || !strcmp(a->name, "PI-CC") || !strcmp(a->name, "PI-RC");
        const double loud_limit = metal ? 6.0 : !strcmp(a->name, "EFM-CY") ? 1.5 : !strcmp(a->name, "EFM-BD") ? 3.0 : 0.5;
        const int ok = loud < loud_limit && balance < (metal ? 16.0 : 2.0);
        printf("%-7s hits within %.2f dB, bands within %.2f dB (weak bands scaled)%s\n", a->name, loud, balance, ok ? "" : "  FAIL");
        bad |= !ok;
        free(s); free(t);
    }
    return bad;
}
