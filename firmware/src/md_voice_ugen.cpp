/* SPDX-License-Identifier: MIT
 * md_voice_ugen.cpp - SuperCollider UGen wrapper for the md_voice C voices.
 *
 * The DSP is not touched: each UGen owns one md_voice instance and forwards
 * knobs and triggers through md_voice_instance. See firmware/tests/README.md
 * for the audited behaviour this file implements:
 *
 *   Rate        one instance is the md_voice ABI, which is defined at 44.1 kHz.
 *               A server running at any other rate is refused loudly (silence +
 *               one diagnostic), never silently re-pitched.
 *   Block size  render length is passed straight through, so any server block
 *               size works. The voice's own 32-sample control cadence is
 *               preserved because knobs are only sampled on those boundaries.
 *   Controls    read from control-rate inputs, sampled at each voice control
 *               boundary. The voice then applies its own measured 384-sample
 *               smooth/latch clock, so live edits glide exactly as on hardware.
 *   Triggers    detected as a non-positive to positive transition in the
 *               trigger input and delivered at that sample. Voices that act
 *               immediately (EFM-*) start there; voices that queue until their
 *               next boundary (TRX-*, PI-*) keep that behaviour.
 *   Locks       the optional inputs after the ordinary controls carry per-hit
 *               lock values: inputs N..2N-1 are latched for the 8-control
 *               voices (N = control count), sampled at the trigger edge and
 *               written straight into the voice's control clock. A latch is a
 *               separate path from ordinary knob smoothing: it applies only to
 *               the hit that raised it, and base values stay in the clock
 *               target so the following ordinary change glides from there.
 *   Memory      instance state comes from RTAlloc in the constructor and is
 *               returned in the destructor. The render path allocates nothing,
 *               does no file or lock I/O, and is safe to call on the audio
 *               thread.
 */
#include "SC_PlugIn.h"

#include "md_voice_instance.h"
#include "md_voice_registry.h"

#include <string.h>

static InterfaceTable *ft;

/* The voices advance their control clock in MD_VOICE_BLOCK-sample blocks and
 * this wrapper samples knobs on those same boundaries. Keeping the constant
 * shared instead of re-declared is the whole point. */
#if MD_VOICE_BLOCK != 32
#    error "md_voice_ugen assumes the md_voice 32-sample control cadence"
#endif

namespace {

struct MDVoiceUGen : public Unit {
    void *   state;                                /* md_voice_instance block */
    int      ctlCount;
    int      latchFirst;                           /* first latch input, 0 = none */
    float    ctlLast[MD_VOICE_MAX_CONTROLS];       /* memoised knob targets  */
    int      ctlPrimed[MD_VOICE_MAX_CONTROLS];
    unsigned lockFirst[MD_VOICE_MAX_CONTROLS];     /* latch input index        */
    float    prevTrig;
    int      toBoundary;                           /* samples to next tick   */
    int      rateOk;
};

const int kMDVoiceBlock = MD_VOICE_BLOCK;

inline int isControlRate(const Unit *unit, int index)
{
    return unit->mInput[index]->mCalcRate != calc_FullRate;
}

/* Value of input `index` at sample `sample`. Control-rate wires hold one
 * value, so the sample position is ignored for them. */
inline float inputAt(const Unit *unit, int index, int sample)
{
    if (isControlRate(unit, index)) return IN0(index);
    return IN(index)[sample];
}

void mdVoiceReadControls(MDVoiceUGen *unit, int sample)
{
    void *state = unit->state;
    for (int i = 0; i < unit->ctlCount; ++i) {
        float v = inputAt(unit, i + 1, sample);
        if (unit->ctlPrimed[i] && v == unit->ctlLast[i]) continue;
        unit->ctlLast[i] = v;
        unit->ctlPrimed[i] = 1;
        md_voice_instance_set_control_f(state, (unsigned)i, v);
    }
}

/* Latch the per-hit lock inputs for one trigger edge, at its exact sample.
 * A negative lock input means "no latch" (the sentinel default, which keeps the
 * ordinary smoothed path); 0..127 is latched immediately. */
void mdVoiceLatch(MDVoiceUGen *unit, int sample)
{
    unsigned mask = 0;
    unsigned char values[MD_VOICE_MAX_CONTROLS];
    unsigned char base[MD_VOICE_MAX_CONTROLS];
    if (!unit->latchFirst) { md_voice_instance_latch_reset(unit->state); return; }
    for (int i = 0; i < unit->ctlCount; ++i) {
        float b = inputAt(unit, i + 1, sample);
        base[i] = (unsigned char)(b < 0.0f ? 0.0f : (b > 127.0f ? 127.0f : b));
        float v = inputAt(unit, (int)unit->lockFirst[i], sample);
        if (!(v == v)) continue;                    /* NaN: leave alone */
        if (v < 0.0f) continue;                     /* sentinel: no latch */
        if (v > 127.0f) v = 127.0f;
        values[i] = (unsigned char)(unsigned)v;
        mask |= 1u << i;
    }
    /* Always call: it also restores controls latched by the previous hit. */
    md_voice_instance_latch_controls(unit->state, mask, values, base);
}

void mdVoiceBadRate(MDVoiceUGen *unit, int inNumSamples)
{
    (void)unit;
    ClearUnitOutputs(unit, inNumSamples);
}

/* Shared constructor body. `name` is the UGen class name for diagnostics.
 *
 * Every return path leaves a valid calc function installed: Unit_New does not
 * set one, so an early return without SETCALC would leave the audio thread
 * calling an indeterminate pointer. */
void mdVoiceConstruct(Unit *unitPtr, const char *name,
                      const md_voice_entry *entry)
{
    MDVoiceUGen *unit = (MDVoiceUGen *)unitPtr;

    /* Safe default until the real calc function is installed. */
    SETCALC(mdVoiceBadRate);
    unit->state = 0;
    unit->ctlCount = 0;
    unit->latchFirst = 0;
    unit->prevTrig = 0.0f;
    unit->toBoundary = 0;
    unit->rateOk = 0;
    for (unsigned i = 0; i < MD_VOICE_MAX_CONTROLS; ++i) {
        unit->ctlPrimed[i] = 0;
        unit->ctlLast[i] = 0.0f;
        unit->lockFirst[i] = 0;
    }

    unit->state = (void *)RTAlloc(unit->mWorld,
                                  md_voice_instance_footprint(entry));
    ClearUnitIfMemFailed(unit->state);

    if (md_voice_instance_init(unit->state, entry) != 0) {
        RTFree(unit->mWorld, unit->state);
        unit->state = 0;
        Print("%s: failed to initialise voice state\n", name);
        ClearUnitOutputs(unit, 1);
        unit->mDone = true;
        return;
    }

    unit->ctlCount = (int)md_voice_instance_control_count(unit->state);

    /* Optional per-hit latch inputs directly after the ordinary controls.
     * Absent inputs leave the voice on its ordinary smoothed path. */
    if (md_voice_instance_can_latch(unit->state)
        && unit->mNumInputs >= 1 + 2 * unit->ctlCount) {
        unit->latchFirst = 1 + unit->ctlCount;
        for (int i = 0; i < unit->ctlCount; ++i)
            unit->lockFirst[i] = (unsigned)(unit->latchFirst + i);
    }

    /* Requirement: never silently change pitch or timing. The voice ABI is
     * 44.1 kHz; anything else is a hard, visible failure at construction. */
    const float sr = SAMPLERATE;
    if (!(sr > 44099.0f && sr < 44101.0f)) {
        Print("%s: md_voice is defined at 44100 Hz but the server runs at %g Hz; "
              "output is silenced. Start the server at 44100 Hz.\n",
              name, (double)sr);
        ClearUnitOutputs(unit, 1);
        unit->mDone = true;
        return;
    }
    unit->rateOk = 1;
    ClearUnitOutputs(unit, 1);
}

void mdVoiceDestruct(Unit *unitPtr)
{
    MDVoiceUGen *unit = (MDVoiceUGen *)unitPtr;
    if (unit->state) {
        RTFree(unit->mWorld, unit->state);
        unit->state = 0;
    }
}

/* Render `inNumSamples`. The stream is split at control boundaries (so knobs
 * are sampled on the voice's own 32-sample cadence) and at trigger edges (so a
 * trigger is raised on the exact sample the input goes positive). A voice that
 * defers its trigger to its next boundary still receives it in the same render
 * call, so the result matches one un-split render with the same inputs. */
void mdVoiceRender(MDVoiceUGen *unit, float *out, const float *trig,
                   int inNumSamples)
{
    void *state = unit->state;
    if (!unit->rateOk || !state) {
        for (int i = 0; i < inNumSamples; ++i) out[i] = 0.0f;
        return;
    }

    int pos = 0;
    while (pos < inNumSamples) {
        if (unit->toBoundary == 0) {
            mdVoiceReadControls(unit, pos);
            unit->toBoundary = kMDVoiceBlock;
        }

        /* Run until the next control boundary or the next trigger edge. */
        int run = 0;
        while (pos + run < inNumSamples && run < unit->toBoundary) {
            const float next = inputAt(unit, 0, pos + run);
            if (unit->prevTrig <= 0.0f && next > 0.0f) break;
            unit->prevTrig = next;
            ++run;
        }
        if (run == 0) {
            /* The sample at `pos` starts a trigger. Raise it, then render at
             * least one frame so the loop always progresses. */
            mdVoiceLatch(unit, pos);
            md_voice_instance_trigger(state);
            unit->prevTrig = inputAt(unit, 0, pos);
            run = 1;
            if (unit->toBoundary < 1) unit->toBoundary = 1;
        }

        md_voice_instance_render(state, out + pos, (unsigned)run);
        unit->toBoundary -= run;
        pos += run;
    }
}

/* The `state` member is used both inside the file and by ClearUnitIfMemFailed's
 * Print( ) path, so the type is complete before use. */
} /* namespace */

/* ----------------------------------------------------------------------- *
 * Per-voice unit definitions. The list is generated from the buildable set;
 * see firmware/legacy-sc/tools/gen_sc_classes.py and firmware/legacy-sc/voices.json.
 * ----------------------------------------------------------------------- */
#include "md_voice_voices.inc"
