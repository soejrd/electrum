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
    memset(h->last, 0, sizeof h->last);
}
