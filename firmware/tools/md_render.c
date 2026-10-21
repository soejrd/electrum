/* SPDX-License-Identifier: MIT
 * md_render.c - native reference renderer for the md_voice voices.
 *
 * Drives voices only through md_voice_instance, i.e. exactly the code the UGen
 * uses, but under a plain C main() with no SuperCollider runtime. Emits raw
 * float32 so the plugin's output can be compared sample for sample.
 *
 * Usage:
 *   md_render --voice EFM_BD --frames 4096 --chunk 512 \
 *             --trigger 0,1024 [--set 3:96@512]
 *             [--latch 3:96@1024] [--script FILE] [--raw FILE]
 *
 * --set changes an ordinary (smoothed) knob target. --latch applies a per-hit
 * value through md_voice_instance_latch_controls at that frame, which is what
 * the UGen does at a trigger edge; place it on the trigger frame to model a
 * parameter lock.
 *
 * --script takes a small line-oriented scenario file, which is how the
 * validation tests express dense parameter updates and repeat replacement:
 *   trigger <frame>
 *   set <index> <value> <frame>
 *   reset <frame>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "md_voice_instance.h"
#include "md_voice_registry.h"

typedef struct event {
    enum { EV_TRIGGER, EV_SET, EV_LATCH, EV_RESET } kind;
    int index;
    int value;
    long frame;
} event;

#define MAX_EVENTS 4096

static int parse_script(const char *path, event *ev, int *count)
{
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return -1; }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        char kind[32];
        long frame;
        int index, value;
        if (sscanf(line, " %31s", kind) != 1) continue;
        if (strcmp(kind, "trigger") == 0) {
            if (sscanf(line, " %*s %ld", &frame) != 1) { fclose(f); return -1; }
            if (*count >= MAX_EVENTS) { fclose(f); return -1; }
            ev[*count] = (event){ EV_TRIGGER, 0, 0, frame };
            ++*count;
        } else if (strcmp(kind, "set") == 0) {
            if (sscanf(line, " %*s %d %d %ld", &index, &value, &frame) != 3) {
                fclose(f); return -1;
            }
            if (*count >= MAX_EVENTS) { fclose(f); return -1; }
            ev[*count] = (event){ EV_SET, index, value, frame };
            ++*count;
        } else if (strcmp(kind, "reset") == 0) {
            if (sscanf(line, " %*s %ld", &frame) != 1) { fclose(f); return -1; }
            if (*count >= MAX_EVENTS) { fclose(f); return -1; }
            ev[*count] = (event){ EV_RESET, 0, 0, frame };
            ++*count;
        }
    }
    fclose(f);
    return 0;
}

static int cmp_event(const void *a, const void *b)
{
    const event *x = a, *y = b;
    if (x->frame != y->frame) return (x->frame > y->frame) - (x->frame < y->frame);
    /* At one frame: ordinary sets, then latches, then reset, then the trigger,
     * so a lock is in place for the hit it belongs to. Indexed by EV_* order:
     * TRIGGER, SET, LATCH, RESET. */
    static const int order[] = { 3 /* trigger */, 0 /* set */, 1 /* latch */,
                                 2 /* reset */ };
    return order[x->kind] - order[y->kind];
}

/* Apply the current latch values; set_control marks "latched" per event. */
static unsigned char latchValues[MD_VOICE_MAX_CONTROLS];
static unsigned char latchBase[MD_VOICE_MAX_CONTROLS];
/* `--latch 3:96@F` names a control locked for the hit at F. Latches are applied
 * at the trigger, exactly as the UGen does (including the base restore for
 * controls the previous hit locked), so a latch without a trigger has no
 * effect. `--set` supplies the ordinary base used for that restore. */
static unsigned latchMask;

static void note_latch(const event *e)
{
    if ((unsigned)e->index >= MD_VOICE_MAX_CONTROLS) return;
    latchValues[e->index] = (unsigned char)(e->value > 127 ? 127 : e->value);
    latchMask |= 1u << (unsigned)e->index;
}

int main(int argc, char **argv)
{
    const char *voice = NULL, *script = NULL, *raw = NULL;
    long frames = 4096;
    int chunk = 512;
    long triggers[64];
    int ntrig = 0;
    event ev[MAX_EVENTS];
    int nev = 0;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--voice") && i + 1 < argc) voice = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
        else if (!strcmp(argv[i], "--chunk") && i + 1 < argc) chunk = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--trigger") && i + 1 < argc) {
            char *spec = argv[++i], *tok = strtok(spec, ",");
            while (tok && ntrig < 64) { triggers[ntrig++] = atol(tok); tok = strtok(NULL, ","); }
        } else if (!strcmp(argv[i], "--set") && i + 1 < argc) {
            int index, value; long frame;
            if (sscanf(argv[++i], "%d:%d@%ld", &index, &value, &frame) != 3) {
                fprintf(stderr, "bad --set (want INDEX:VALUE@FRAME)\n"); return 2;
            }
            ev[nev++] = (event){ EV_SET, index, value, frame };
        } else if (!strcmp(argv[i], "--latch") && i + 1 < argc) {
            int index, value; long frame;
            if (sscanf(argv[++i], "%d:%d@%ld", &index, &value, &frame) != 3) {
                fprintf(stderr, "bad --latch (want INDEX:VALUE@FRAME)\n"); return 2;
            }
            ev[nev++] = (event){ EV_LATCH, index, value, frame };
        } else if (!strcmp(argv[i], "--script") && i + 1 < argc) script = argv[++i];
        else if (!strcmp(argv[i], "--raw") && i + 1 < argc) raw = argv[++i];
        else if (!strcmp(argv[i], "--list")) {
            unsigned n; const md_voice_entry *e = md_voice_registry(&n);
            for (unsigned k = 0; k < n; ++k)
                printf("%s\t%s\t%u\t%u\t%zu\n", e[k].sc_suffix, e[k].display,
                       e[k].machine_id, e[k].voice->control_count,
                       e[k].voice->state_bytes);
            return 0;
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]); return 2;
        }
    }

    if (!voice) { fprintf(stderr, "need --voice (try --list)\n"); return 2; }
    for (int t = 0; t < ntrig; ++t) ev[nev++] = (event){ EV_TRIGGER, 0, 0, triggers[t] };
    if (script && parse_script(script, ev, &nev) != 0) return 2;
    qsort(ev, (size_t)nev, sizeof ev[0], cmp_event);

    const md_voice_entry *entry = md_voice_entry_for_suffix(voice);
    if (!entry) { fprintf(stderr, "unknown voice: %s\n", voice); return 2; }

    void *memory = malloc(md_voice_instance_footprint(entry));
    if (!memory) { perror("malloc"); return 1; }
    if (md_voice_instance_init(memory, entry) != 0) {
        fprintf(stderr, "voice init failed\n"); return 1;
    }

    float *buf = malloc((size_t)chunk * sizeof(float));
    if (!buf) { perror("malloc"); return 1; }
    FILE *out = raw ? fopen(raw, "wb") : stdout;
    if (!out) { perror(raw); return 1; }

    long pos = 0;
    int next_event = 0;
    double peak = 0.0, sum2 = 0.0;
    long emitted = 0;

    while (pos < frames) {
        while (next_event < nev && ev[next_event].frame == pos) {
            const event *e = &ev[next_event++];
            if (e->kind == EV_TRIGGER) {
                /* Same order as mdVoiceLatch + trigger in the UGen. */
                md_voice_instance_latch_controls(memory, latchMask, latchValues,
                                                 latchBase);
                md_voice_instance_trigger(memory);
                latchMask = 0;                 /* latch belongs to one hit */
            } else if (e->kind == EV_SET) {
                md_voice_instance_set_control(memory, (unsigned)e->index,
                                              (unsigned)e->value);
                if ((unsigned)e->index < MD_VOICE_MAX_CONTROLS)
                    latchBase[e->index] = (unsigned char)e->value;
            } else if (e->kind == EV_LATCH) {
                note_latch(e);
            }
            else { md_voice_instance_reset(memory);
                   memset(latchValues, 0, sizeof latchValues); }
        }
        /* Do not run past the next scheduled event: it must land on its frame. */
        long limit = frames - pos;
        if (next_event < nev) {
            long until = ev[next_event].frame - pos;
            if (until < limit) limit = until;
        }
        if (limit > chunk) limit = chunk;
        if (limit <= 0) { fprintf(stderr, "event ordering error\n"); return 1; }

        md_voice_instance_render(memory, buf, (unsigned)limit);
        for (long i = 0; i < limit; ++i) {
            const double v = buf[i];
            if (v != v) { fprintf(stderr, "non-finite sample at %ld\n", pos + i); return 1; }
            if (v > peak) peak = v;
            if (-v > peak) peak = -v;
            sum2 += v * (double)v;
        }
        if (raw) fwrite(buf, sizeof(float), (size_t)limit, out);
        pos += limit;
        emitted += limit;
    }

    fflush(out);
    if (raw) fclose(out);
    fprintf(stderr,
            "voice=%s frames=%ld chunk=%d peak=%.6f rms=%.6f\n",
            entry->sc_suffix, emitted, chunk, peak,
            emitted ? sqrt(sum2 / (double)emitted) : 0.0);
    free(buf);
    free(memory);
    return 0;
}
