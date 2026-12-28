// SPDX-License-Identifier: MIT
#include "bohm_kick.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace md {
namespace {
constexpr float pi = 3.14159265358979f;
constexpr int table_size = 1024, table_count = 6;
// Wavetable positions 0..5: sine, soft triangle, saw-ish, rounded square,
// odd-rich square, even-rich pulse. Harmonics stop at 24 so the body (30-700 Hz
// fundamentals) stays clear of the Nyquist even without band-limited sets.
struct Tables {
    std::array<std::array<float, table_size + 1>, table_count> t{};
    Tables() {
        for (int w = 0; w < table_count; ++w) {
            float peak = 0;
            for (int i = 0; i < table_size; ++i) {
                float x = 0, ph = 2 * pi * i / table_size;
                for (int h = 1; h <= 24; ++h) {
                    float a = 0;
                    switch (w) {
                    case 0: a = h == 1; break;
                    case 1: a = (h & 1) ? ((h >> 1 & 1) ? -1.f : 1.f) / float(h * h) : 0; break;
                    case 2: a = 1.f / h; break;
                    case 3: a = (h & 1) ? 1.f / (h * (1 + h * .08f)) : 0; break;
                    case 4: a = (h & 1) ? 1.f / h : 0; break;
                    default: a = h == 1 ? 1.f : (h & 1) ? 0 : .6f / h; break;
                    }
                    x += a * std::sin(h * ph);
                }
                t[w][i] = x;
                peak = std::max(peak, std::fabs(x));
            }
            for (int i = 0; i < table_size; ++i) t[w][i] /= peak;
            t[w][table_size] = t[w][0];
        }
    }
};
const Tables& tables() { static const Tables instance; return instance; }
inline float unit(float v) { return std::clamp(v, 0.f, 127.f) / 127.f; }
inline float coeff(float seconds) { return std::exp(-1.f / (std::max(seconds, 1e-5f) * sample_rate)); }
} // namespace

BohmKick::BohmKick() { tables(); reset(); }

float BohmKick::length_seconds(float v) { return .06f * std::pow(30.f, unit(v)); } // 60 ms .. 1.8 s
float BohmKick::fundamental_hz(float pitch, int note) {
    return c1_hz * std::exp2(unit(pitch)) * std::exp2((note - 60) / 12.f);
}
void BohmKick::set_fx(int amount, BohmFx type) {
    fx_amount_ = std::clamp(amount, 0, 127);
    fx_type_ = type < BohmFx::Count ? type : BohmFx::Tube;
}
void BohmKick::reset() {
    base_.fill(64);
    active_ = gate_ = false;
    phase_ = 0; env_ = 0; trs_env_ = 0; trs_lp_ = 0; excess_ = 0;
    bass_lp_ = dc_x_ = dc_y_ = hold_ = 0; hold_count_ = 0;
    noise_ = 1; velocity_ = 1; stage_ = 3;
}
void BohmKick::note_on(const Hit& hit, const Controls& base) {
    std::array<float, source_controls> v;
    for (unsigned c = 0; c < source_controls; ++c)
        v[c] = float((hit.lock_mask & (1u << c)) ? hit.locks[c] : base[c]) + float(fine_[c]) * .01f;
    base_ = base;
    // Pitch and CURVE. 808 settles quickly, 909 sweeps longer and from higher up.
    // The sweep time is absolute, so a short LENGTH can end before the fundamental.
    f0_ = fundamental_hz(v[PITCH], hit.trigger.note);
    float curve = unit(v[CURVE]);
    mult_ = 2.2f + curve * 3.6f;                     // start ratio above f0
    excess_ = mult_ - 1;
    excess_k_ = coeff(.022f + curve * .085f);        // sweep time constant
    phase_ = 0;
    // Body envelope. LENGTH is the total time of the one-shot (without a held gate).
    float len = length_seconds(v[LENGTH]);
    float att = .0005f + std::pow(unit(v[ATTACK]), 2.f) * .012f;
    att_inc_ = 1.f / (att * sample_rate);
    sus_ = std::pow(unit(v[SUSTAIN]), 2.f);
    float decay_t = len * .22f;
    dec_k_ = coeff(decay_t / 4.f);                   // exponential approach to the sustain level
    t_hold_ = len * .6f * sample_rate;               // when release may start without a held gate
    rel_len_ = std::max(len * .4f * sample_rate, 1.f);
    t_ = 0; env_ = 0; stage_ = 0; gate_ = true; active_ = true;
    // COLOR: wavetable position starts at COLOR and relaxes toward a quarter of it.
    color_ = unit(v[COLOR]) * (table_count - 1);
    color_k_ = coeff(len * .35f);
    pos_ = 1.f;                                      // 1 -> 0 factor of the relaxation
    // Transient: ATTACK sets its level, TRS DECAY its length, TRS TONE the filter.
    trs_amp_ = .05f + unit(v[ATTACK]) * .2f;
    trs_env_ = 1;
    trs_k_ = coeff(.0012f + std::pow(unit(v[TRS_DECAY]), 1.5f) * .045f);
    float cutoff = 300.f * std::pow(60.f, unit(v[TRS_TONE])); // 300 Hz .. 18 kHz
    trs_a_ = 1.f - std::exp(-2.f * pi * std::min(cutoff, 18000.f) / sample_rate);
    trs_lp_ = 0;
    noise_ = 22222u + hit.trigger.note * 7919u;      // deterministic per note, no allocation
    velocity_ = hit.trigger.velocity / 127.f;
}

float BohmKick::fx(float x) {
    if (fx_amount_ <= 0) return x;
    float a = fx_amount_ / 127.f;
    float g = 1.f + a * 7.f;
    switch (fx_type_) {
    case BohmFx::Tube: { // asymmetric soft saturation, DC removed
        float y = std::tanh(g * x + .25f * a * x * x) / std::tanh(g + .25f * a);
        float out = y - dc_x_ + .995f * dc_y_;
        dc_x_ = y; dc_y_ = out;
        return out * .6f; // headroom for the DC-blocker overshoot
    }
    case BohmFx::Bass: { // drive only the low band, keep the top clean
        bass_lp_ += .02f * (x - bass_lp_);
        float lo = bass_lp_, hi = x - lo;
        return (std::tanh((1.f + a * 10.f) * lo) / std::tanh(1.f + a * 10.f) * .7f + hi) * .85f;
    }
    case BohmFx::Soft: return std::tanh(g * x) / std::tanh(g) * .95f;
    case BohmFx::Hard: return std::clamp(g * x, -1.f, 1.f) * .9f;
    case BohmFx::Wavefold: { // triangle fold, odd-symmetric
        float y = g * x * .5f;
        return (4.f * std::fabs(y * .25f + .25f - std::floor(y * .25f + .75f)) - 1.f) * .95f;
    }
    case BohmFx::Bitcrush: {
        float levels = std::exp2(std::max(2.f, 15.f - 13.f * a));
        return std::round(x * levels) / levels;
    }
    default: { // sample-rate reduction by sample and hold
        unsigned n = 1 + unsigned(a * 23.f);
        if (hold_count_ % n == 0) hold_ = x;
        ++hold_count_;
        return hold_;
    }
    }
}

void BohmKick::render(float* mono, std::uint32_t frames) {
    const auto& tb = tables().t;
    for (std::uint32_t i = 0; i < frames; ++i) {
        if (!active_) { mono[i] = 0; continue; }
        // pitch
        float f = f0_ * (1.f + excess_);
        excess_ *= excess_k_;
        phase_ += f / sample_rate;
        phase_ -= std::floor(phase_);
        // wavetable position relaxes over time
        pos_ *= color_k_;
        float pos = color_ * (.25f + .75f * pos_);
        int w = std::min(int(pos), table_count - 2);
        float wf = pos - w;
        float ph = phase_ * table_size;
        int k = int(ph);
        float fr = ph - k;
        float s0 = tb[w][k] + (tb[w][k + 1] - tb[w][k]) * fr;
        float s1 = tb[w + 1][k] + (tb[w + 1][k + 1] - tb[w + 1][k]) * fr;
        float body = s0 + (s1 - s0) * wf;
        // envelope
        switch (stage_) {
        case 0: env_ += att_inc_; if (env_ >= 1) { env_ = 1; stage_ = 1; } break;
        case 1: env_ = sus_ + (env_ - sus_) * dec_k_; if (std::fabs(env_ - sus_) < 1e-4f) stage_ = 2; break;
        case 2: env_ = sus_; break;
        default: break;
        }
        if (stage_ < 3 && t_ >= t_hold_ && !gate_) { stage_ = 3; release_from_ = env_; rel_pos_ = 0; }
        if (stage_ == 3) {
            float x = rel_pos_ / rel_len_;
            if (x >= 1) { active_ = false; env_ = 0; }
            else { float r = 1.f - x; env_ = release_from_ * r * r; rel_pos_ += 1; }
        }
        t_ += 1;
        // transient: filtered noise burst plus a short high click tone
        noise_ = noise_ * 1664525u + 1013904223u;
        float n = (int32_t(noise_) >> 8) / 8388608.f;
        trs_lp_ += trs_a_ * (n - trs_lp_);
        float trs = trs_lp_ * trs_env_ * trs_amp_;
        trs_env_ *= trs_k_;
        float mix = (body * env_ * .72f + trs) * velocity_;
        float out = fx(mix);
        mono[i] = std::clamp(out, -1.f, 1.f);
    }
}
} // namespace md
