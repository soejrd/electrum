/* Copyright (C) 2026 A Thousand Details. GPL-3.0 with additional terms: see NOTICE. */
/* Modified for md-controller by tools/vendor_8w8.py: converted to single precision
 * (double -> float, float literals and libm calls; tanh from w8_fastmath.h).
 * Not the original 8W8. */
/*
 * w8_circuit_common.h — the blocks the 808's voice circuits share.
 *
 * The TR-808 does not have eleven different voice designs. It has a handful
 * of blocks wired up in different arrangements: a trigger pulse, a shaper
 * that turns it into two spikes, a bridged-T network that rings, and an
 * op-amp that cannot swing past its rails. Werner, Abel and Smith's analysis
 * of the bass drum names those blocks, and their paper notes that the snare,
 * the toms and congas, and the rim shot and claves "all use bridged-T
 * networks in similar ways to the bass drum".
 *
 * So they live here, once, rather than being copied per voice — a copy that
 * drifts is worse than no sharing at all.
 *
 * GPL-3.0.
 */
#ifndef W8_CIRCUIT_COMMON_H
#define W8_CIRCUIT_COMMON_H
#include "w8_fastmath.h"

#include <math.h>

namespace w8 {

static const float kCircPi = 3.14159265358979323846f;

/*
 * The pulse shaper.
 *
 * A first-order high shelf followed by a diode. The shelf passes the high
 * frequencies of the CPU's 1 ms trigger pulse and throws away its body, which
 * leaves two spikes — one per edge — and those spikes are what actually kick
 * the bridged-T network. The diode then holds negative excursions at about
 * one diode drop, which is why the rising and falling edges do not simply
 * cancel each other out.
 *
 * From the bass drum's R162/R163/C40: 0.045 at DC rising to unity, cornering
 * at (R162+R163)/(R162 R163 C40) = 2.36 kHz. Other voices use the same
 * topology with their own values; the defaults here are the bass drum's.
 */
class PulseShaper {
public:
    void init(const float _sampleRate,
              const float _r1 = 4.7e3f,
              const float _r2 = 100.0e3f,
              const float _c  = 0.015e-6f)
    {
        const float sr = _sampleRate >= 8000.0f ? _sampleRate : 44100.0f;
        dc_ = _r1 / (_r1 + _r2);
        const float corner = (_r1 + _r2) / (_r1 * _r2 * _c);
        a_ = expf(-corner / sr);
        state_ = 0.0f;
    }

    void reset() { state_ = 0.0f; }

    /* `gate` is the trigger voltage while the pulse is high, 0 otherwise. */
    float process(const float _gate)
    {
        state_ = _gate + a_ * (state_ - _gate);
        float v = (_gate - state_) + dc_ * state_;
        /*  V+ >= 0 : V+
         *  V+ <  0 : 0.71 (e^V+ - 1)      — one diode drop, clamped
         * The exponent is floored because a large negative excursion would
         * otherwise underflow to the same answer more slowly. */
        if(v < 0.0f) v = 0.71f * (expf(v > -20.0f ? v : -20.0f) - 1.0f);
        return v;
    }

private:
    float a_ = 0.0f, dc_ = 0.045f, state_ = 0.0f;
};

/*
 * Op-amp saturation.
 *
 * Not a detail. With a decay pot up, a bridged-T's loop gain approaches unity
 * and a linear loop would run away; on the hardware the uPC4558 simply cannot
 * swing past its rails, so the note grows until the clip stops it and then
 * decays. That is where a long 808 note's slightly sat-on quality comes from.
 */
static inline float opampClip(const float _v, const float _rail = 12.0f)
{
    return _rail * w8_tanhf(_v / _rail);
}

/*
 * A bridged-T network, as a resonator.
 *
 * Constant-peak-gain two-pole bandpass, unity at f0, transposed direct form
 * II — the form the paper recommends, because the coefficients here are
 * constantly time-varying and TDF-II behaves well under that.
 *
 * Normalising the peak to unity is what makes a feedback gain around this
 * mean exactly "loop gain". It also throws away the network's real forward
 * gain, so anything using it has to put that back on the input side. See
 * bd_forward_gain().
 */
class BridgedT {
public:
    void reset() { z1_ = z2_ = 0.0f; }

    void set(const float _f0, const float _q, const float _sr)
    {
        const float f = _f0 < 20.0f ? 20.0f : (_f0 > _sr * 0.4f ? _sr * 0.4f : _f0);
        const float q = _q < 0.3f ? 0.3f : (_q > 60.0f ? 60.0f : _q);
        const float w0 = 2.0f * kCircPi * f / _sr;
        const float alpha = sinf(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0_ =  alpha / a0;
        a1_ = -2.0f * cosf(w0) / a0;
        a2_ = (1.0f - alpha) / a0;
    }

    float process(const float _x)
    {
        const float y = b0_ * _x + z1_;
        z1_ = -a1_ * y + z2_;          /* b1 is zero for a bandpass */
        z2_ = -b0_ * _x - a2_ * y;
        return y;
    }

private:
    float b0_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f, z1_ = 0.0f, z2_ = 0.0f;
};

/*
 * The two numbers a bridged-T's component values give you.
 *
 *   f0 = 1 / (2 pi sqrt(R1 R2 C1 C2))
 *   Q  = (1/2) sqrt(R2 / R1)
 *
 * R1 is the shunt arm and R2 the series arm. Both forms are in the bass drum
 * paper; the frequency one is also how Werner derives the snare's two
 * networks from the service notes' component values.
 */
static inline float bridgedTFreq(const float _r1, const float _r2,
                                  const float _c1, const float _c2)
{
    return 1.0f / (2.0f * kCircPi * sqrtf(_r1 * _r2 * _c1 * _c2));
}

static inline float bridgedTQ(const float _r1, const float _r2)
{
    return 0.5f * sqrtf(_r2 / _r1);
}

/* one-pole high pass */
class OnePoleHP {
public:
    void set(const float _f, const float _sr)
    { a_ = expf(-2.0f * kCircPi * _f / _sr); z_ = y_ = 0.0f; }
    float process(const float _x)
    { y_ = a_ * (y_ + _x - z_); z_ = _x; return y_; }
    void reset() { z_ = y_ = 0.0f; }
private:
    float a_ = 0, z_ = 0, y_ = 0;
};

/*
 * A multiple-feedback (Deliyannis) bandpass, from its component values.
 *
 * The other filter the 808 builds over and over. Where the bridged-T rings in
 * a feedback loop and makes a drum, this one just shapes noise, and the hand
 * clap's is the clearest example: R342 in, C128 and C129 equal, R334 around
 * the op-amp, no shunt leg to ground.
 *
 * With C1 = C2 = C and no shunt resistor:
 *
 *   f0 = 1 / (2 pi C sqrt(Rin Rf))
 *   Q  = (1/2) sqrt(Rf / Rin)
 *
 * Realised with BridgedT, which is the same constant-peak-gain two-pole
 * bandpass — the MFB's own passband gain (Rf / 2 Rin) is a property of the
 * stage, not of the response, so anything using this puts it back on the
 * input side exactly as the bridged-T voices do.
 */
static inline float mfbBandpassFreq(const float _rin, const float _rf,
                                     const float _c)
{
    return 1.0f / (2.0f * kCircPi * _c * sqrtf(_rin * _rf));
}

static inline float mfbBandpassQ(const float _rin, const float _rf)
{
    return 0.5f * sqrtf(_rf / _rin);
}

} /* namespace w8 */

#endif /* W8_CIRCUIT_COMMON_H */
