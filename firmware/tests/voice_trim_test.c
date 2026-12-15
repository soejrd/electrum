/* Trimmed voices (MD_VOICE_TRIM=1, reference/machines/common/md_sleep.h) against the
 * same voices as built for the desktop. Trimming is allowed to change samples, not
 * the sound: with random knobs, every hit must keep its loudness within 0.5 dB and
 * its low/mid/high balance within 2 dB (bands within 30 dB of the hit's loudest; noise
 * alone moves a band by about 1.5 dB). */
#include "md_voice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define TRIMMED(X) X(trx_oh) X(trx_cy) X(trx_b2) X(efm_cy) \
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
                if (ta < 1e-6) continue; /* knobs that give (almost) silence */
                if (getenv("TRIM_DEBUG") && fabs(db(ta, tb)) > 0.5) printf("  %s run %d hit %d: %.1f dB rms, %+.2f dB\n", a->name, run, hit, 10 * log10(ta / HIT), db(ta, tb));
                loud = fmax(loud, fabs(db(ta, tb)));
                const double top = fmax(ea[0], fmax(ea[1], ea[2]));
                for (int k = 0; k < 3; ++k) if (ea[k] > top * 1e-3) balance = fmax(balance, fabs(db(ea[k], eb[k])));
            }
        }
        const int ok = loud < 0.5 && balance < 2.0;
        printf("%-7s hits within %.2f dB, bands within %.2f dB%s\n", a->name, loud, balance, ok ? "" : "  FAIL");
        bad |= !ok;
        free(s); free(t);
    }
    return bad;
}
