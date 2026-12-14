/* TRX-SD sleeps between hits. The same voice built without sleeping must give
 * exactly the same samples: long rests, hits and knob changes at any sample,
 * hits into a tail, and any render size. */
#include "md_voice.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trx/sd/md_trx_sd.h"
extern const md_voice md_voice_trx_sd_awake;
static unsigned seed = 2463534242u;
static unsigned rnd(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
int main(void)
{
    const md_voice *a = &md_voice_trx_sd, *b = &md_voice_trx_sd_awake;
    md_trx_sd *x = calloc(1, a->state_bytes), *y = calloc(1, b->state_bytes);
    unsigned long silent = 0, total = 0, wakes = 0;
    for (int run = 0; run < 400; ++run) {
        a->init(x); b->init(y);
        for (unsigned i = 0; i < a->control_count; ++i) {
            const unsigned v = i == 1 ? rnd() % 60 : rnd() % 128;   /* mostly short decays */
            a->set_control(x, i, v); b->set_control(y, i, v);
        }
        for (int hit = 0; hit < 12; ++hit) {
            /* Some hits land in the tail, most after a rest of up to 1.5 s. */
            unsigned left = 1 + (rnd() % 4 ? rnd() % 66150 : rnd() % 2000);
            while (left) {
                float p[64], q[64];
                unsigned n = rnd() % 3 ? 64 : 1 + rnd() % 64;
                if (n > left) n = left;
                if (rnd() % 60 == 0) {
                    const unsigned i = rnd() % a->control_count, v = rnd() % 128;
                    a->set_control(x, i, v); b->set_control(y, i, v);
                }
                a->render(x, p, n); b->render(y, q, n);
                if (memcmp(p, q, n * sizeof *p)) { printf("differs: run %d hit %d\n", run, hit); return 1; }
                for (unsigned i = 0; i < n; ++i) silent += q[i] == 0;
                total += n; left -= n;
            }
            /* The sleeping copy stops its attack cursor; the other runs on. */
            wakes += x->attack_cursor != y->attack_cursor;
            a->trigger(x); b->trigger(y);
        }
    }
    printf("identical over %lu samples, %lu%% silent; %lu hits woke the voice\n", total, 100 * silent / total, wakes);
    assert(wakes > 500);
    free(x); free(y);
    return 0;
}
