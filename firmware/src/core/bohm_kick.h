// SPDX-License-Identifier: MIT
// Original kick engine written from the documented behaviour of the Bohm
// eurorack kick (wavetable body + transient synth + FX section). No code or
// wavetables from that product are used.
#pragma once
#include "engine.h"
#include <cstdint>

namespace md {
// Panel controls in Controls order (SOURCE page 1, encoders A-H). The FX amount
// and type belong to a second parameter page; until that exists they are set
// through BohmKick::set_fx() and default to off.
enum BohmControl { PITCH, CURVE, COLOR, ATTACK, SUSTAIN, LENGTH, TRS_DECAY, TRS_TONE };
enum class BohmFx : std::uint8_t { Tube, Bass, Soft, Hard, Wavefold, Bitcrush, Decim, Count };

class BohmKick final : public Machine {
public:
    static constexpr float c1_hz = 32.70f; // PITCH 0; PITCH 127 is C2 (65.41 Hz)
    BohmKick();
    // FX amount 0 bypasses the section. Values outside 0..127 are clamped.
    void set_fx(int amount, BohmFx type);
    bool accepts(const Trigger&) const override { return true; }
    void set_base(const Controls& base) override { base_ = base; }
    void set_fine(const Controls& hundredths) override { fine_ = hundredths; }
    void note_on(const Hit& hit, const Controls& base) override;
    void note_off() override { gate_ = false; }
    void reset() override;
    void render(float* mono, std::uint32_t frames) override;
    // Test/inspection helpers.
    static float length_seconds(float v);
    static float fundamental_hz(float pitch, int note = 60);
    bool active() const { return active_; }
private:
    float shape(float x) const;
    float fx(float x);
    Controls base_{}, fine_{};
    int fx_amount_ = 0;
    BohmFx fx_type_ = BohmFx::Tube;
    bool active_ = false, gate_ = false;
    // oscillator
    float phase_ = 0, f0_ = 40, excess_ = 0, excess_k_ = 1, mult_ = 1;
    // body envelope
    int stage_ = 0; // 0 attack 1 decay 2 sustain 3 release
    float env_ = 0, att_inc_ = 0, dec_k_ = 0, sus_ = 0, rel_k_ = 0, t_ = 0, t_hold_ = 0, release_from_ = 0, rel_pos_ = 0, rel_len_ = 1;
    float color_ = 0, color_k_ = 1, pos_ = 0;
    // transient
    float trs_env_ = 0, trs_k_ = 0, trs_amp_ = 0, trs_lp_ = 0, trs_a_ = 0;
    std::uint32_t noise_ = 1;
    float velocity_ = 1;
    // fx state
    float bass_lp_ = 0, dc_x_ = 0, dc_y_ = 0, hold_ = 0;
    unsigned hold_count_ = 0;
};
} // namespace md
