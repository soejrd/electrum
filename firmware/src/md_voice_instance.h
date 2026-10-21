/* SPDX-License-Identifier: MIT
 * md_voice_instance.h - host-agnostic wrapper around one md_voice instance.
 *
 * Owns the caller-allocated voice state, forwards triggers and 0..127 control
 * targets, and renders arbitrary frame counts. It does not know about
 * SuperCollider, allocate memory, or touch the file system: the SuperCollider
 * UGen and the native reference harness both drive the same code, so the two
 * can be compared sample for sample.
 *
 * Alignment: the md_voice ABI requires state aligned to at least sizeof(double).
 * This wrapper aligns to MD_VOICE_STATE_ALIGN (64) so instances also satisfy a
 * host allocator that hands back 64-byte-aligned blocks, and so that every
 * instance owns its own cache line instead of sharing one.
 *
 * Cadence: the voices advance their own smoothed, latched control clock in
 * 32-sample blocks and remember the intra-block position across render calls.
 * Render length is therefore free; the wrapper never re-quantises it, so a
 * 32/64/256/512-frame host block produces the same signal as one long call.
 */
#ifndef MD_VOICE_INSTANCE_H
#define MD_VOICE_INSTANCE_H

#include <stddef.h>
#include "md_voice.h"
#include "md_voice_registry.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MD_VOICE_STATE_ALIGN 64u

/* Worst-case bytes the caller must supply for one instance. */
size_t md_voice_instance_footprint(const md_voice_entry *entry);

/* Bind `memory` (footprint bytes) to `entry` and run the voice init so it
 * starts silent. `memory` may be any alignment; the wrapper aligns internally.
 * Returns 0 on success, -1 on bad arguments. */
int md_voice_instance_init(void *memory, const md_voice_entry *entry);

/* The voice's own descriptor, for control names/count. */
const md_voice *md_voice_instance_voice(const void *memory);

/* Number of controls, 0..127 each, or 0 for a null instance. */
unsigned md_voice_instance_control_count(const void *memory);

/* True when every control still holds the value it was initialised with. */
int md_voice_instance_controls_pristine(const void *memory);

/* Queue one control target. Out-of-range values are clamped to 0..127 by the
 * voice's own set_control path. No-op for an unknown index. */
void md_voice_instance_set_control(void *memory, unsigned index, unsigned value);

/* Same, from a float in knob units. NaN and values outside 0..127 are clamped;
 * nothing here rounds to a 14-bit grid, because the voice clock does that. */
void md_voice_instance_set_control_f(void *memory, unsigned index, float value);

/* Raise the voice's trigger. Queued by the voice until its next boundary where
 * the voice does not apply it immediately. */
void md_voice_instance_trigger(void *memory);

/* Render `frames` mono samples into `out`. `frames` may be any positive count. */
void md_voice_instance_render(void *memory, float *out, unsigned frames);

/* Reset to the post-init silent state (same path as init, no re-allocation). */
void md_voice_instance_reset(void *memory);

#ifdef __cplusplus
}
#endif

#endif /* MD_VOICE_INSTANCE_H */
