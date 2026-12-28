/* SPDX-License-Identifier: MIT
 * md_voice_instance.c - see md_voice_instance.h. */
#include "md_voice_instance.h"
#include <string.h>

/* Header lives inline so a misaligned caller pointer is corrected once, at
 * init, and never again. `aligned` is what the voice sees. */
typedef struct md_voice_instance_hdr {
    const md_voice_entry *entry;
    void *                aligned;   /* 64-byte aligned voice state */
    unsigned char         last[MD_VOICE_MAX_CONTROLS];
    unsigned              primed;    /* last[] holds a value already sent */
    unsigned              latch_prev;/* controls latched by the previous hit */
} md_voice_instance_hdr;

static void *align_up(void *p, size_t alignment)
{
    size_t v = (size_t)p;
    return (void *)((v + alignment - 1u) & ~(size_t)(alignment - 1u));
}

size_t md_voice_instance_footprint(const md_voice_entry *entry)
{
    if (!entry || !entry->voice) return 0;
    return sizeof(md_voice_instance_hdr) + MD_VOICE_STATE_ALIGN
           + entry->voice->state_bytes;
}

static md_voice_instance_hdr *hdr_of(const void *memory)
{
    return (md_voice_instance_hdr *)memory;
}

int md_voice_instance_init(void *memory, const md_voice_entry *entry)
{
    if (!memory || !entry || !entry->voice) return -1;
    md_voice_instance_hdr *h = hdr_of(memory);
    h->entry = entry;
    h->aligned = align_up((unsigned char *)memory + sizeof(md_voice_instance_hdr),
                          MD_VOICE_STATE_ALIGN);

    /* Zero first: several voices rely on every field being defined before
     * init() runs, and reading indeterminate bytes would be undefined. */
    memset(h->aligned, 0, entry->voice->state_bytes);
    entry->voice->init(h->aligned);

    h->primed = 0;
    h->latch_prev = 0;
    memset(h->last, 0, sizeof h->last);
    return 0;
}

const md_voice *md_voice_instance_voice(const void *memory)
{
    const md_voice_instance_hdr *h = hdr_of(memory);
    return (h && h->entry) ? h->entry->voice : 0;
}

unsigned md_voice_instance_control_count(const void *memory)
{
    const md_voice *v = md_voice_instance_voice(memory);
    return v ? v->control_count : 0;
}

int md_voice_instance_controls_pristine(const void *memory)
{
    const md_voice_instance_hdr *h = hdr_of(memory);
    return h && h->primed == 0;
}

void md_voice_instance_set_control(void *memory, unsigned index, unsigned value)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    if (!h || !h->entry) return;
    const md_voice *v = h->entry->voice;
    if (index >= v->control_count) return;
    if (value > 127u) value = 127u;
    if (h->primed && h->last[index] == (unsigned char)value) return; /* no-op */
    h->last[index] = (unsigned char)value;
    v->set_control(h->aligned, index, value);
}

void md_voice_instance_set_control_f(void *memory, unsigned index, float value)
{
    if (!(value == value)) return; /* NaN: a host bug; leave the target alone */
    if (value < 0.0f) value = 0.0f;
    if (value > 127.0f) value = 127.0f;
    md_voice_instance_set_control(memory, index, (unsigned)value);
}

void md_voice_instance_trigger(void *memory)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    if (!h || !h->entry) return;
    h->entry->voice->trigger(h->aligned);
}

/* Every wrapped voice embeds md_control_clock as its first control state; the
 * generated registry records the exact offset per voice (offsetof), so this
 * never guesses at the layout. */
static md_control_clock *clock_of(md_voice_instance_hdr *h)
{
    if (!h || !h->entry || !h->entry->voice) return 0;
    if (h->entry->clock_offset + sizeof(md_control_clock)
        > h->entry->voice->state_bytes) return 0;
    return (md_control_clock *)((unsigned char *)h->aligned
                                + h->entry->clock_offset);
}

int md_voice_instance_can_latch(const void *memory)
{
    return clock_of((md_voice_instance_hdr *)memory) != 0;
}

static void latch_one(md_voice_instance_hdr *h, md_control_clock *c,
                      unsigned i, unsigned v)
{
    const float f = (float)(v > 127u ? 127u : v);
    /* Every field, because voices differ in what they read at the trigger:
     * EFM-BD reads current[], while TRX-SD republishes current[] from raw[]
     * when it applies a queued trigger. Writing all four makes the latch exact
     * for both and leaves the clock with no residual glide. */
    c->target[i] = f;
    c->raw[i] = f;
    c->current[i] = f;
    c->pending[i] = f;
    h->last[i] = (unsigned char)f;
    h->primed = 1;
}

int md_voice_instance_latch_controls(void *memory, unsigned mask,
                                     const unsigned char *values,
                                     const unsigned char *base)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    md_control_clock *c = clock_of(h);
    if (!c) return -1;
    if (mask >> c->count) mask &= (1u << c->count) - 1u;   /* ignore extras */
    unsigned restore = h->latch_prev & ~mask;
    for (unsigned i = 0; i < c->count; ++i) {
        if (mask & (1u << i)) {
            if (values) latch_one(h, c, i, values[i]);
        } else if (restore & (1u << i)) {
            if (base) latch_one(h, c, i, base[i]);
        }
    }
    /* A pending publish would otherwise overwrite current[] at the next
     * boundary with a pre-latch smoothed value. */
    if (mask || (restore && base)) c->pending_valid = 0;
    h->latch_prev = mask;
    return 0;
}

void md_voice_instance_refine(void *memory, const unsigned char *hundredths,
                              unsigned latched)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    md_control_clock *c = clock_of(h);
    if (!c || !hundredths) return;
    for (unsigned i = 0; i < c->count; ++i) {
        const unsigned whole = h->last[i];
        if ((unsigned)c->target[i] != whole) continue;
        float exact = (float)whole + (float)hundredths[i] * 0.01f;
        if (exact > 127.0f) exact = 127.0f;
        c->target[i] = exact;
        if (latched >> i & 1u) c->raw[i] = c->current[i] = c->pending[i] = exact;
    }
}

void md_voice_instance_latch_reset(void *memory)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    if (h) h->latch_prev = 0;
}

void md_voice_instance_render(void *memory, float *out, unsigned frames)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    if (!h || !h->entry || !out) return;
    h->entry->voice->render(h->aligned, out, frames);
}

void md_voice_instance_reset(void *memory)
{
    md_voice_instance_hdr *h = hdr_of(memory);
    if (!h || !h->entry) return;
    const md_voice *v = h->entry->voice;
    memset(h->aligned, 0, v->state_bytes);
    v->init(h->aligned);
    h->primed = 0;
    h->latch_prev = 0;
    memset(h->last, 0, sizeof h->last);
}
