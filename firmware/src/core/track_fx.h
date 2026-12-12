// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <array>
#include <algorithm>
#include "fx_parameters.h"
#include "PhysicalModeling/resonator.h"
namespace md {
// DaisySP Svf::Process (2x oversampled Chamberlin SVF, MIT, see
// vendor-src/daisysp) reduced to what TrackFx uses: drive 0, low and high
// outputs only, and state that can be set when a bypassed stage re-engages.
struct ChamberlinSvf {
    float freq=.25f,damp=0,low=0,band=0;
    void clear(){low=band=0;}
    // One sample; returns the low (Low()) or high (High()) output.
    template<bool high_out> float process(float in){
        float notch=in-damp*band;
        float l=low+freq*band;
        float h=notch-l;
        float b=freq*h+band;
        float out=.5f*(high_out?h:l);
        notch=in-damp*b;
        l=l+freq*b;
        h=notch-l;
        band=freq*h+b;low=l;
        return out+.5f*(high_out?h:l);
    }
};
// DaisySP OnePole::Process with the mode fixed at compile time.
struct OnePoleLp {
    float g=0,gi=1,state=0;
    void set(float tan_g){g=tan_g;gi=1.f/(1.f+g);}
    float process(float in){float lp=(g*in+state)*gi;state=g*(in-lp)+lp;return lp;}
};
class TrackFx {
    ChamberlinSvf hp_,lp_;
    OnePoleLp hp1_,lp1_,lp2_;
    daisysp::ResonatorSvf<4> modal_[2];
    std::array<float,1352> line_{};
    float damp_[4]{},apx_[4]{},apy_[4]{};
    float lengths_[4]{},from_lengths_[4]{},taps_[4]{},from_taps_[4]{},gains_[4]{};
    float freq_[8]{},q_[8]{},gain_[8]{};
    FxValues filter_=filter_defaults,reson_=resonator_defaults;
    unsigned clock_=0,write_=0,quiet_=0;
    int model_=0,fade_=0,note_=60,stage_=0;
    float envelope_=0,key_=0,damping_=1,allpass_=0,peak_=0;
    bool ringing_=false;
    FxValues cached_filter_{},cached_reson_{};
    int cached_note_=-1,cached_model_=-1;
    float cached_env_=-1,cached_key_=-999;
    float hp_hz_=1,lp_hz_=20000;
    bool hp_bypass_=true,lp_bypass_=true,lp_warm_=false;
    // Coefficient caches: resonance index, and the cutoffs the stages were set for.
    int res_index_=-1,drive_index_=-1;float hp_root_=0,lp_root_=0,hp_scale_=1,lp_scale_=1,hp_set_=-1,lp_set_=-1;
    unsigned envelope_delay_=0;
    float drive_amount_=0,drive_gain_=1,drive_makeup_=1;
    void coefficients();
    void resonator_coefficients();
    void clear_resonator();
    float resonator(float,unsigned clock);
    void control_step();
    template<bool drive,bool low,bool high> unsigned filter_span(float*,unsigned);
public:
    TrackFx(){reset();}
    void reset();
    void controls(const FxValues& filter,const FxValues& reson){filter_=filter;reson_=reson;}
    void trigger(int note);
    float process(float);
    // Split only for routing SRR between the resonator and filter. Call once
    // each, in this order, per sample; process() remains the neutral wrapper.
    float process_resonator(float);
    float process_filter(float);
    // Block form of process(): identical output to n calls of process() as long
    // as controls() and trigger() are only called between blocks. The resonator
    // and filter run span by span between 16-sample control points, with filter
    // state kept in registers (cheaper on the Seed than per-sample calls).
    void process(float* io,unsigned n);
    float envelope()const{return envelope_;}
    float high_cutoff()const{return hp_hz_;}
    float low_cutoff()const{return lp_hz_;}
    float resonator_note()const{return std::clamp(reson_[1]+key_,0.f,127.f);}
};
}
