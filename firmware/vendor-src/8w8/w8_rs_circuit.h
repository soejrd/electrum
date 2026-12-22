/* Copyright (C) 2026 A Thousand Details. GPL-3.0 with additional terms: see NOTICE. */
/* Modified for md-controller by tools/vendor_8w8.py: converted to single precision
 * (double -> float, float literals and libm calls; tanh from w8_fastmath.h).
 * Not the original 8W8. */
/*
 * w8_rs_circuit.h — the TR-808 claves, from the circuit, and the maracas.
 *
 * WHAT HAPPENED TO THE RIM SHOT. This file used to model both sides of the
 * hardware's RS/CL channel. The rim was built twice from the schematic —
 * first as the two bridged-T networks alone, then with the trigger edge's
 * wideband crack over them — and both lost on hardware to the oscillator rim
 * in w8_rim.h, the second badly. The rim lane runs that voice, tuned to a
 * recorded 808 rim, and the rim modelling is GONE from here rather than left
 * as unreachable code pretending to be a rim shot.
 *
 * The measurements that pass are kept in the git history for whoever tries
 * again: the reference's first four milliseconds are the 1788 Hz network
 * under a crack reaching past 13 kHz, and by six milliseconds the tock is
 * 19 dB down while the 461 Hz body carries the note alone. What none of the
 * component values explain is the CHARACTER of that crack, and guessing at
 * it twice is what produced two voices worse than the oscillator rim.
 *
 * WHAT IS DERIVED — service schematic, RIM SHOT / CLAVES block:
 *
 *   The claves' network (IC20): R308 820k series, C117 = C119 2.2 nF, and
 *   SW11 in the CL position leaving R312 ~1k in the shunt arm.
 *       f0 = 1/(2 pi sqrt(R1 R2 C1 C2)) = 2524 Hz
 *       Q  = (1/2) sqrt(R2/R1)          = 14.3
 *   Roland's own plugin, with the kit switch flipped programmatically,
 *   measures the claves at 2518 Hz — agreement to a quarter percent.
 *
 * WHAT IS FITTED — the loop gain. The network sits in op-amp feedback and
 * a bridged-T at Q 14 alone rings for 8 ms where the reference rings for
 * 30, so the second amp around IC20 is a regeneration path; its gain is
 * fitted to that measured ring time.
 *
 * GPL-3.0.
 */
#ifndef W8_RS_CIRCUIT_H
#define W8_RS_CIRCUIT_H

#include <math.h>

#include "w8_dsp.h"
#include "w8_circuit_common.h"

namespace w8 {

/* the claves' network — IC20 with SW11 in the CL position */
static const float kRS_R308  = 820.0e3f;
static const float kRS_C2    = 2.2e-9f;
static const float kRS_ShuntCL = 1.0e3f;   /* R312 alone */

/* FITTED to Roland's render: the claves ring 30 ms to 1% of peak, where
 * the network's bare Q gives 8. */
static const float kRS_LoopClave = 0.74f;

/* fitted so a default hit peaks near 1.0 into the shared lane trim */
static const float kRS_OutClave = 0.55f;

class ClaveCircuit {
public:
    void init(const float _sr)
    {
        sr_ = _sr;
        shaper_.init(_sr);
        reset();
    }

    bool active() const { return active_; }

    /*
     * tuneRatio  multiplies the network's centre — a ratio, because the
     *            hardware has no tuning here at all and a note would lie.
     * decayScale 0..1 from the Decay pot: pot centre IS the measured
     *            hardware ring, the ends halve and double it.
     * accentV    trigger volts, 4..14.
     */
    void trigger(const float _tuneRatio, const float _decayScale,
                 const float _accentV)
    {
        const float r = _tuneRatio < 0.25f ? 0.25f : (_tuneRatio > 4.0f ? 4.0f : _tuneRatio);
        const float d = (float)(_decayScale < 0.0f ? 0.0f
                                 : (_decayScale > 1.0f ? 1.0f : _decayScale));
        const float stretch = powf(4.0f, d - 0.5f);

        bt_.set(bridgedTFreq(kRS_ShuntCL, kRS_R308, kRS_C2, kRS_C2) * r,
                bridgedTQ(kRS_ShuntCL, kRS_R308), sr_);
        g_ = 1.0f - (1.0f - kRS_LoopClave) / stretch;
        if(g_ < 0.0f) g_ = 0.0f;

        accentV_     = (float)_accentV;
        gateSamples_ = (int)(0.001f * sr_);
        active_ = true;
        quiet_  = 0;
    }

    float process()
    {
        if(!active_) return 0.0f;

        float gate = 0.0f;
        if(gateSamples_ > 0) { gate = accentV_; --gateSamples_; }
        const float strike = shaper_.process(gate);

        const float y0 = bt_.process(strike + g_ * opampClip(fb_));
        fb_ = y0;
        const float y = y0 * kRS_OutClave;

        if(!(y > -50.0f && y < 50.0f)) { reset(); return 0.0f; }
        const float o = (float)y;
        if(o > 3.2e-5f || o < -3.2e-5f) quiet_ = 0;
        else if(++quiet_ > 300) active_ = false;
        return o;
    }

private:
    void reset()
    {
        bt_.reset();
        fb_ = 0.0f;
        gateSamples_ = 0;
        active_ = false; quiet_ = 0;
    }

    float sr_ = 44100.0f;
    float g_ = 0.0f, fb_ = 0.0f;
    float accentV_ = 8.0f;
    int    gateSamples_ = 0;
    bool   active_ = false;
    int    quiet_ = 0;

    PulseShaper shaper_;
    BridgedT    bt_;
};

/*
 * The maracas — HAND CLAP / MARACAS block, MA side of SW12.
 *
 * White noise from the machine's WN bus, high-passed hard, through the same
 * swing-VCA family as everything else, under a fast envelope. The corner
 * and the times are fitted to Roland's render with the kit switch flipped
 * to MA: energy centred 9.6-13 kHz, to 1% of peak in 39 ms, attack inside
 * two milliseconds.
 */
class MaracasCircuit {
public:
    void init(const float _sr)
    {
        sr_ = _sr;
        rng_.seed(0x808AAAC5u);
        setTune(1.0f);
        active_ = false; quiet_ = 0;
    }

    bool active() const { return active_; }

    /*
     * attack01  the Attack pot's POSITION, 0..1 — not a time in seconds.
     *
     * THE POT USED TO DO NOTHING. It fed the Engine A maracas, and when the
     * Engine switches came off that branch went with it while this trigger
     * never took an attack at all: the knob stayed on the panel, resolved a
     * slot, and changed not one sample. Measured, not guessed — every
     * position hashed identically.
     *
     * It scales the FITTED attack rather than replacing it. kMA_AtkTau is
     * 1.2 ms because that is what Roland's own render measures, and the
     * scale is (position / default position) squared, which is exactly 1.0
     * at the shipped default — so the maracas that was signed off does not
     * move, and the knob opens a musical range either side: about 0.2 ms at
     * the bottom for a dry tsk, about 19 ms at the top for a soft shh.
     */
    void trigger(const float _tuneRatio, const float _decaySec,
                 const float _attack01, const float _accentV)
    {
        setTune(_tuneRatio);
        const float t = _decaySec > 0.008f ? (float)_decaySec : 0.008f;
        levelA_ = 0.0f;
        const float a = (float)dsp::clampf(_attack01, 0.0f, 1.0f) / kMA_AtkDefault01;
        float atk = kMA_AtkTau * a * a;
        if(atk < 2.0e-4f) atk = 2.0e-4f;      /* a floor, not a click */
        atkCoef_ = expf(-1.0f / (atk * sr_));
        decCoef_ = expf(-1.0f / ((t * 0.85f / logf(100.0f)) * sr_));   /* meter-calibrated */
        peak_ = (float)_accentV / 8.0f;
        rising_ = true;
        active_ = true; quiet_ = 0;
    }

    float process()
    {
        if(!active_) return 0.0f;
        if(rising_)
        {
            levelA_ = peak_ + (levelA_ - peak_) * atkCoef_;
            if(levelA_ > peak_ * 0.99f) rising_ = false;
        }
        else levelA_ *= decCoef_;

        const float n = (float)rng_.white();
        const float y = hpB_.process(hpA_.process(n)) * levelA_ * kMA_OutScale;

        const float o = (float)y;
        if(o > 3.2e-5f || o < -3.2e-5f) quiet_ = 0;
        else if(++quiet_ > 300) active_ = false;
        return o;
    }

private:
    static constexpr float kMA_OutScale = 1.9f;   /* fitted, shared trim */

    /* The attack Roland's render measures: inside two milliseconds. */
    static constexpr float kMA_AtkTau = 0.0012f;
    /*
     * The Attack pot's shipped default POSITION, 32/127 — spelled as the
     * float division the engine performs, so the scale lands on exactly 1.0
     * there and the default hit is bit-identical. Written as a double it
     * would sit an ulp away and move the voice; the snare's Decay fix
     * learned that one.
     */
    static constexpr float kMA_AtkDefault01 = (float)(32.0f / 127.0f);

    void setTune(const float _r)
    {
        const float r = _r < 0.25f ? 0.25f : (_r > 4.0f ? 4.0f : _r);
        hpA_.set(6300.0f * r > 15000.0f ? 15000.0f : 6300.0f * r, sr_);
        hpB_.set(4600.0f * r > 12000.0f ? 12000.0f : 4600.0f * r, sr_);
    }

    float sr_ = 44100.0f;
    float levelA_ = 0, atkCoef_ = 0, decCoef_ = 0, peak_ = 1.0f;
    bool   rising_ = false;
    bool   active_ = false;
    int    quiet_ = 0;

    OnePoleHP hpA_, hpB_;
    dsp::NoiseGen  rng_;
};

} /* namespace w8 */

#endif /* W8_RS_CIRCUIT_H */
