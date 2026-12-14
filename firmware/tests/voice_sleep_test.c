/* Voices sleep between hits (reference/machines/common/md_sleep.h). The same
 * voices built without sleeping must give exactly the same samples: long rests,
 * hits and knob changes at any sample, hits into a tail, and any render size. */
#include "md_voice.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
unsigned long md_voice_sleeps;
#define VOICES(X) X(trx_bd) X(trx_sd) X(trx_cp) X(trx_ch) X(trx_oh) X(trx_cb) X(trx_cl) \
    X(trx_rs) X(trx_xt) X(efm_sd) X(efm_hh) X(efm_xt)
#define DECLARE(v) extern const md_voice md_voice_##v, md_voice_##v##_awake;
VOICES(DECLARE)
#define PAIR(v) { &md_voice_##v, &md_voice_##v##_awake },
static const struct { const md_voice *a, *b; } pairs[] = { VOICES(PAIR) };
extern const md_voice md_voice_trx_ma, md_voice_trx_ma_awake, md_voice_trx_cy, md_voice_trx_cy_awake;
static unsigned seed = 2463534242u;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static int compare(const md_voice *a, const md_voice *b, int runs)
{
    void *x = calloc(1, a->state_bytes), *y = calloc(1, b->state_bytes);
    unsigned long total = 0, before = md_voice_sleeps;
    int bad = 0;
    for (int run = 0; run < runs && !bad; ++run) {
        a->init(x); b->init(y);
        for (unsigned i = 0; i < a->control_count; ++i) {
            const unsigned v = i == 1 ? rnd() % 60 : rnd() % 128;   /* mostly short decays */
            a->set_control(x, i, v); b->set_control(y, i, v);
        }
        /* Every other run keeps its knobs still, so that tails can settle. */
        const unsigned turns = run & 1 ? 60 : 1000000;
        for (int hit = 0; hit < 12 && !bad; ++hit) {
            /* Some hits land in the tail, most after a rest of up to 3 s. */
            unsigned left = 1 + (rnd() % 4 ? rnd() % 132300 : rnd() % 2000);
            while (left && !bad) {
                float p[64], q[64];
                unsigned n = rnd() % 3 ? 64 : 1 + rnd() % 64;
                if (n > left) n = left;
                if (rnd() % turns == 0) {
                    const unsigned i = rnd() % a->control_count, v = rnd() % 128;
                    a->set_control(x, i, v); b->set_control(y, i, v);
                }
                a->render(x, p, n); b->render(y, q, n);
                for (unsigned i = 0; i < n; ++i) bad |= p[i] != q[i];
                if (bad) printf("%s differs: run %d hit %d\n", a->name, run, hit);
                total += n; left -= n;
            }
            a->trigger(x); b->trigger(y);
        }
    }
    const unsigned long slept = md_voice_sleeps - before;
    if (!bad) printf("%-7s identical over %lu samples, asleep %lu%%\n", a->name, total, 3200 * slept / total);
    free(x); free(y);
    if (!bad && slept < total / 32 / 10) { printf("%s hardly sleeps\n", a->name); bad = 1; }
    return bad;
}
/* TRX-MA and CY freeze while silent instead. Their first hit and the moment
 * they fall silent are exactly those of the always-running voice, and the next
 * hit is the same however long the rest was. */
static int frozen(const md_voice *a, const md_voice *b)
{
    enum { length = 8192 * 32, next = 4416 };
    static float p[length], q[length], first[next];
    void *x = calloc(1, a->state_bytes), *y = calloc(1, b->state_bytes);
    int bad = 0, compared = 0;
    for (int run = 0; run < 60 && !bad; ++run) {
        unsigned knobs[MD_VOICE_MAX_CONTROLS];
        for (unsigned i = 0; i < a->control_count; ++i) knobs[i] = i == 1 ? rnd() % 60 : rnd() % 128;
        for (int rest = 0; rest < 3; ++rest) {
            a->init(x); b->init(y);
            for (unsigned i = 0; i < a->control_count; ++i) { a->set_control(x, i, knobs[i]); b->set_control(y, i, knobs[i]); }
            a->trigger(x); b->trigger(y);
            a->render(x, p, length); b->render(y, q, length);
            for (unsigned i = 0; i < length; ++i) bad |= p[i] != q[i];
            unsigned end = length;
            while (end && p[end - 1] == 0) --end;
            if (end + 64 > length) break;       /* still sounding */
            for (int i = 0; i < rest * 777; ++i) a->render(x, p, 32);
            a->trigger(x); a->render(x, p, next);
            if (!rest) { memcpy(first, p, sizeof first); continue; }
            for (unsigned i = 0; i < next; ++i) bad |= p[i] != first[i];
            ++compared;
        }
    }
    if (!bad) printf("%-7s first hit exact, %d later hits the same after any rest\n", a->name, compared);
    if (bad || compared < 40) { printf("%s fails\n", a->name); bad = 1; }
    free(x); free(y);
    return bad;
}
int main(int argc, char **argv)
{
    int bad = 0;
    for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; ++i)
        bad |= compare(pairs[i].a, pairs[i].b, argc > 1 ? atoi(argv[1]) : 40);
    bad |= frozen(&md_voice_trx_ma, &md_voice_trx_ma_awake);
    bad |= frozen(&md_voice_trx_cy, &md_voice_trx_cy_awake);
    return bad;
}
