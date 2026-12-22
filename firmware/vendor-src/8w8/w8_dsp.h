/* Copyright (C) 2026 A Thousand Details. GPL-3.0 with additional terms: see NOTICE. */
/* Modified for md-controller by tools/vendor_8w8.py: converted to single precision
 * (double -> float, float literals and libm calls; tanh from w8_fastmath.h).
 * Not the original 8W8. */
/*
 * w8_dsp.h — the small DSP building blocks the 8W8 voices share: noise,
 * a segmented envelope, three filters, a biquad and three oscillators.
 *
 * GPL-3.0.
 */
#ifndef W8_DSP_H
#define W8_DSP_H

#include <math.h>
#include <stdint.h>

namespace dsp {

static const float kPi    = 3.14159265358979323846f;
static const float kTwoPi = 6.28318530717958647693f;
static const float kSqrt2 = 1.41421356237309504880f;

/* Envelopes step once per control block and are ramped across it, so the
 * block size is audible: a zero-length segment still lasts one block. */
static const int kBlockSize = 64;

inline float midicps(const float _note)
{
    return 440.0f * powf(2.0f, (_note - 69.0f) / 12.0f);
}

inline float clampf(const float _x, const float _lo, const float _hi)
{
    return _x < _lo ? _lo : (_x > _hi ? _hi : _x);
}

/* ---- noise ------------------------------------------------------------ */

/*
 * Combined Tausworthe generator (taus88), and white() — uniform on [-1, 1).
 * Seeded per voice, so a voice's noise is the same every time it is built.
 */
class NoiseGen {
public:
    void seed(uint32_t s)
    {
        /* Each component needs a minimum seed: s1 > 1, s2 > 7, s3 > 15. */
        s1_ = 1243598713u ^ s; if(s1_ <  2u) s1_ = 1243598713u;
        s2_ = 3093459404u ^ s; if(s2_ <  8u) s2_ = 3093459404u;
        s3_ = 1821928721u ^ s; if(s3_ < 16u) s3_ = 1821928721u;
    }

    uint32_t next32()
    {
        s1_ = ((s1_ & 0xFFFFFFFEu) << 12) ^ (((s1_ << 13) ^ s1_) >> 19);
        s2_ = ((s2_ & 0xFFFFFFF8u) <<  4) ^ (((s2_ <<  2) ^ s2_) >> 25);
        s3_ = ((s3_ & 0xFFFFFFF0u) << 17) ^ (((s3_ <<  3) ^ s3_) >> 11);
        return s1_ ^ s2_ ^ s3_;
    }

    /* Put 23 random bits in the mantissa of a float in [2,4), subtract 3. */
    float white()
    {
        union { uint32_t u; float f; } u;
        u.u = 0x40000000u | (next32() >> 9);
        return u.f - 3.0f;
    }

private:
    uint32_t s1_ = 1243598713u, s2_ = 3093459404u, s3_ = 1821928721u;
};

/* ---- envelopes -------------------------------------------------------- */

/*
 * One envelope segment: a target level, a time and a curve.
 *
 * The curve shape is
 *     level + (end - level) * (1 - e^{curve·t}) / (1 - e^{curve}),  t in [0,1]
 * computed incrementally (a1, a2, b1, grow below). |curve| < 0.001 is linear.
 */
struct EnvSeg {
    float endLevel;
    float durSeconds;
    float curve;
};

#define W8_ENV_MAX_SEGS 4

/*
 * A segmented envelope that runs at control rate — one step per 64-sample
 * block — and is ramped linearly across each block.
 *
 * The control rate matters. A segment of zero duration still lasts one whole
 * control period (1.45 ms at 44.1k), so an envelope that starts at a `click`
 * level and jumps to 1 in "zero" time holds that click level for 1.45 ms. That
 * pre-level is an audible part of the attack; at audio rate it would vanish.
 */
class Env {
public:
    /* _startLevel is the level at t=0; segs[i] carries each target and time. */
    void set(const float _startLevel, const EnvSeg *_segs, const int _count,
             const float _sampleRate)
    {
        start_ = _startLevel;
        count_ = _count > W8_ENV_MAX_SEGS ? W8_ENV_MAX_SEGS : _count;
        ctrlRate_ = _sampleRate / (float)kBlockSize;
        for(int i = 0; i < count_; ++i) seg_[i] = _segs[i];
        rewind();
    }

    void rewind()
    {
        segIndex_ = 0;
        level_    = start_;
        done_     = count_ == 0;
        armSegment();
        prev_  = start_;
        cur_   = start_;
        phase_ = kBlockSize;   /* forces a control step on the first sample */
    }

    bool done() const { return done_; }

    /* One audio-rate sample: step on block boundaries, ramp in between. */
    float next()
    {
        if(phase_ >= kBlockSize)
        {
            phase_ = 0;
            prev_  = cur_;
            cur_   = stepControl();
        }
        /* t = n/64 for n = 0..63: the first sample of a block is exactly the
         * previous control value, and the ramp never quite reaches `cur`. */
        const float t = (float)phase_ / (float)kBlockSize;
        ++phase_;
        return prev_ + (cur_ - prev_) * t;
    }

private:
    /*
     * A segment runs a whole number of control periods, truncated, and at
     * least one. The curve rate is computed over that same integer count,
     * and a one-period segment is always linear.
     */
    void armSegment()
    {
        if(segIndex_ >= count_) { done_ = true; return; }
        const EnvSeg &s = seg_[segIndex_];

        counter_ = (int)((float)s.durSeconds * ctrlRate_);
        if(counter_ < 1) counter_ = 1;

        const float end = (float)s.endLevel;
        if(counter_ == 1 || fabsf((float)s.curve) < 0.001f)
        {
            linear_ = true;
            grow_   = (end - level_) / (float)counter_;
        }
        else
        {
            linear_ = false;
            const float a1 = (end - level_) / (1.0f - expf((float)s.curve));
            a2_   = level_ + a1;
            b1_   = a1;
            grow_ = expf((float)s.curve / (float)counter_);
        }
    }

    /* Exactly one control period along the segment chain. */
    float stepControl()
    {
        if(done_) return (float)level_;

        if(linear_) level_ += grow_;
        else      { b1_ *= grow_; level_ = a2_ - b1_; }

        if(--counter_ <= 0)
        {
            /* No snap to the target: the small shortfall carries into the
             * next segment. */
            ++segIndex_;
            armSegment();
        }
        return (float)level_;
    }

    EnvSeg seg_[W8_ENV_MAX_SEGS] = {};
    int    count_ = 0;
    int    segIndex_ = 0;
    int    counter_ = 1;
    float ctrlRate_ = 44100.0f / 64.0f;
    float level_ = 0.0f;
    float grow_ = 0.0f, a2_ = 0.0f, b1_ = 0.0f;
    bool   linear_ = true, done_ = true;
    float  start_ = 0.0f;
    float  prev_ = 0.0f, cur_ = 0.0f;
    int    phase_ = kBlockSize;
};

/* ---- filters ----------------------------------------------------------
 *
 * LPF and HPF are 2nd-order Butterworth (bilinear transform) sharing a
 * Direct Form II core:
 *     y0  = in + b1·y1 + b2·y2
 *     out = a0·(numerator over y0, y1, y2)
 * Only the numerator differs — the sign of the "2·y1" term is the whole
 * difference between the lowpass and the highpass.
 */

class LPF {
public:
    void set(const float _freq, const float _sr)
    {
        const float pfreq = _freq * (kTwoPi / _sr) * 0.5f;
        const float C  = 1.0f / tanf(pfreq);
        const float C2 = C * C;
        const float s2C = C * kSqrt2;
        a0_ = 1.0f / (1.0f + s2C + C2);
        b1_ = -2.0f * (1.0f - C2) * a0_;
        b2_ = -(1.0f - s2C + C2) * a0_;
    }
    void reset() { y1_ = y2_ = 0.0f; }
    float process(const float _in)
    {
        const float y0 = (float)_in + b1_ * y1_ + b2_ * y2_;
        const float out = a0_ * (y0 + 2.0f * y1_ + y2_);
        y2_ = y1_; y1_ = y0;
        return (float)out;
    }
private:
    float y1_ = 0.0f, y2_ = 0.0f, a0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f;
};

class HPF {
public:
    void set(const float _freq, const float _sr)
    {
        const float pfreq = _freq * (kTwoPi / _sr) * 0.5f;
        const float C  = tanf(pfreq);
        const float C2 = C * C;
        const float s2C = C * kSqrt2;
        a0_ = 1.0f / (1.0f + s2C + C2);
        b1_ = 2.0f * (1.0f - C2) * a0_;
        b2_ = -(1.0f - s2C + C2) * a0_;
    }
    void reset() { y1_ = y2_ = 0.0f; }
    float process(const float _in)
    {
        const float y0 = (float)_in + b1_ * y1_ + b2_ * y2_;
        const float out = a0_ * (y0 - 2.0f * y1_ + y2_);
        y2_ = y1_; y1_ = y0;
        return (float)out;
    }
private:
    float y1_ = 0.0f, y2_ = 0.0f, a0_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f;
};

/*
 * RBJ-cookbook biquad with a highpass and a peaking-EQ setter. b1 and b2 are
 * stored already negated, so the recursion adds them. Gains in dB convert to
 * amplitude as 10^(db/40).
 */
class Biquad {
public:
    void reset() { y1_ = y2_ = 0.0f; }

    /* Highpass. _rq is the RECIPROCAL of Q: Butterworth is sqrt(2). */
    void setHiPass(const float _freq, const float _rq, const float _sr)
    {
        const float w0 = kTwoPi * _freq / _sr;
        const float cosw0 = cosf(w0);
        const float i = 1.0f + cosw0;
        const float alpha = sinf(w0) * 0.5f * _rq;
        const float rz = 1.0f / (1.0f + alpha);
        a0_ = i * 0.5f * rz;
        a1_ = -i * rz;
        a2_ = a0_;
        b1_ = cosw0 * 2.0f * rz;
        b2_ = (1.0f - alpha) * -rz;
    }

    /* Peaking EQ. _rq is the reciprocal of Q, _db the boost or cut. */
    void setPeakEQ(const float _freq, const float _rq, const float _db,
                   const float _sr)
    {
        const float a  = powf(10.0f, _db * 0.025f);
        const float w0 = kTwoPi * _freq / _sr;
        const float alpha = sinf(w0) * 0.5f * _rq;
        const float rz = 1.0f / (1.0f + (alpha / a));
        b1_ = 2.0f * rz * cosf(w0);
        a0_ = (1.0f + (alpha * a)) * rz;
        a1_ = -b1_;
        a2_ = (1.0f - (alpha * a)) * rz;
        b2_ = (1.0f - (alpha / a)) * -rz;
    }

    float process(const float _in)
    {
        const float y0 = (float)_in + b1_ * y1_ + b2_ * y2_;
        const float out = a0_ * y0 + a1_ * y1_ + a2_ * y2_;
        y2_ = y1_; y1_ = y0;
        return (float)out;
    }

private:
    float y1_ = 0.0f, y2_ = 0.0f;
    float a0_ = 1.0f, a1_ = 0.0f, a2_ = 0.0f, b1_ = 0.0f, b2_ = 0.0f;
};

/* ---- oscillators ------------------------------------------------------
 *
 * All three emit the current sample and THEN advance the phase.
 */

/* Sine. */
class SineOsc {
public:
    void set(const float _freq, const float _sr) { inc_ = kTwoPi * _freq / _sr; }
    void reset(const float _phase) { phase_ = _phase; }
    float process()
    {
        const float v = sinf((float)phase_);
        phase_ += inc_;
        if(phase_ > kTwoPi) phase_ -= kTwoPi;
        return v;
    }
    /* Frequency-modulated form, for voices whose pitch is an envelope. */
    float process(const float _freq, const float _sr)
    {
        inc_ = kTwoPi * _freq / _sr;
        return process();
    }
private:
    float phase_ = 0.0f, inc_ = 0.0f;
};

/*
 * Triangle, bipolar -1..1, phase in [0, 4). Not band-limited: the corners
 * alias.
 */
class TriOsc {
public:
    void reset(const float _iphase)
    {
        phase_ = fmodf(_iphase, 4.0f);
        if(phase_ < 0.0f) phase_ += 4.0f;
    }
    float process(const float _freq, const float _sr)
    {
        const float z = (float)(phase_ > 1.0f ? 2.0f - phase_ : phase_);
        phase_ += 4.0f * _freq / _sr;
        if(phase_ >= 3.0f) phase_ -= 4.0f;
        return z;
    }
private:
    float phase_ = 0.0f;
};

/*
 * Pulse, UNIPOLAR 0..1 — callers that sum several remove the DC themselves.
 * The wrap sample forces the opposite polarity, so a duty of exactly 0 or 1
 * still makes a tick rather than silence. Naive, like the Schmitt-trigger
 * squares it stands in for.
 */
class PulseOsc {
public:
    void reset(const float _iphase) { phase_ = _iphase; }
    float process(const float _freq, const float _duty, const float _sr)
    {
        float z;
        if(phase_ >= 1.0f) { phase_ -= 1.0f; z = _duty <= 0.5f ? 1.0f : 0.0f; }
        else              { z = phase_ < _duty ? 1.0f : 0.0f; }
        phase_ += _freq / _sr;
        return z;
    }
private:
    float phase_ = 0.0f;
};

} /* namespace dsp */

#endif /* W8_DSP_H */
