// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <memory>
#include <array>
#include <algorithm>
#include "fx_parameters.h"
#include "PhysicalModeling/resonator.h"
namespace md {
// DaisySP Svf::Process (2x oversampled Chamberlin SVF, MIT, see
// vendor-src/daisysp) reduced to what TrackFx uses: drive 0, low and high
// outputs only, and state that can be set when a bypassed stage re-engages.
// The two passes over one input are linear, so tune() combines them into one
// state step. Its coefficients describe changes of the state, which keeps low
// cutoffs as accurate in float as the two-pass form (worst error against
// doubles -113 dB; the two-pass form reaches -109 dB).
struct ChamberlinSvf {
    float low=0,band=0;
    float bu=0,bb=0,lu=0,lo=0,lb=0,ho=1,hb=0;
    void clear(){low=band=0;}
    // Field by field: a plain struct copy goes through memory on the Seed.
    ChamberlinSvf registers()const{
        ChamberlinSvf r;r.low=low;r.band=band;r.bu=bu;r.bb=bb;r.lu=lu;r.lo=lo;r.lb=lb;r.ho=ho;r.hb=hb;return r;
    }
    void state(const ChamberlinSvf& r){low=r.low;band=r.band;}
    void tune(float f,float damp){
        const float k=damp+f,p=1-f*k,q=f*k*.5f;
        bu=f*(1+p);bb=-f*(k*(1+p)+f);   // band change from (input-low) and band
        lu=f*f;                         // low change; its band term is bu
        lo=.5f*lu;lb=f*(1+.5f*p);       // mean of the two low outputs, minus low
        ho=1-q;hb=-.5f*(k*(1+p)+f);     // mean of the two high outputs
    }
    // One sample; returns the low (Low()) or high (High()) output.
    template<bool high_out> float process(float in){
        const float u=in-low,b=band;
        const float out=high_out?ho*u+hb*b:low+(lo*u+lb*b);
        band=b+(bu*u+bb*b);
        low=low+(lu*u+bu*b);
        return out;
    }
};
// DaisySP OnePole::Process (low-pass) in its equivalent integrator form.
struct OnePoleLp {
    float gain=0,state=0;
    void set(float tan_g){gain=tan_g/(1.f+tan_g);}
    float process(float in){const float v=(in-state)*gain,lp=state+v;state=lp+v;return lp;}
};
class TrackFx {
    ChamberlinSvf hp_,lp_;
    OnePoleLp hp1_,lp1_,lp2_;
    daisysp::ResonatorSvf<4> modal_[2];
    std::unique_ptr<float[]> own_;
    float* line_;                                  // the delay line of the resonators, line_floats long
    float damp_[4]{},apx_[4]{},apy_[4]{};
    float lengths_[4]{},from_lengths_[4]{},taps_[4]{},from_taps_[4]{},gains_[4]{};
    float freq_[8]{},q_[8]{},gain_[8]{};
    // Seed builds (MD_VOICE_TRIM): the eight MODAL modes as direct-form band-passes
    // with the mode gain folded in, about half the work of the SVF batches.
    float mb_[8]{},ma1_[8]{},ma2_[8]{},my1_[8]{},my2_[8]{},mx1_=0,mx2_=0;
    void modal_span(const float* excitation,float* wet,unsigned n);
    FxSound filter_=exact(filter_defaults),reson_=exact(resonator_defaults);
    float attack_step_=0,decay_step_=0;             // of the envelope, for each control point; from the tables when their knob moves
    unsigned clock_=0,write_=0,quiet_=0;
    int model_=0,fade_=0,note_=60,stage_=0;
    float envelope_=0,key_=0,damping_=1,allpass_=0,peak_=0;
    bool ringing_=false;
    FxSound cached_filter_{},cached_reson_{};
    int cached_note_=-1,cached_model_=-1;
    float cached_env_=-1,cached_key_=-999;
    float hp_hz_=1,lp_hz_=20000;
    bool hp_bypass_=true,lp_bypass_=true,lp_warm_=false;
    // Coefficient caches: resonance index, and the cutoffs the stages were set for.
    float res_index_=-1,drive_index_=-1,hp_root_=0,lp_root_=0,hp_scale_=1,lp_scale_=1,hp_set_=-1,lp_set_=-1;
    unsigned envelope_delay_=0;
    float drive_amount_=0,drive_gain_=1,drive_makeup_=1;
    void coefficients();
    void envelope_steps();
    void resonator_coefficients();
    void clear_resonator();
    float resonator(float,unsigned clock);
    template<int count> void delay_span(float*,unsigned);
    void control_step();
    template<bool drive,bool low,bool high> unsigned filter_span(float*,unsigned);
public:
    static constexpr unsigned line_floats=1352;
    // With the line in memory of the caller: a board has too little fast memory for sixteen, and the rest of the state is small.
    explicit TrackFx(float* line):line_(line){std::fill_n(line_,line_floats,0.f);envelope_steps();reset();}
    TrackFx():own_(new float[line_floats]),line_(own_.get()){std::fill_n(line_,line_floats,0.f);envelope_steps();reset();}
    void reset();
    void controls(const FxValues& filter,const FxValues& reson){controls(exact(filter),exact(reson));}
    void controls(const FxSound& filter,const FxSound& reson){
        const bool steps=filter[4]!=filter_[4]||filter[5]!=filter_[5];
        filter_=filter;reson_=reson;if(steps)envelope_steps();
    }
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
    // The filter envelope has run out, so it stays put until the next trigger.
    bool envelope_done()const{return stage_!=1&&envelope_==0;}
    float high_cutoff()const{return hp_hz_;}
    float low_cutoff()const{return lp_hz_;}
    float resonator_note()const{return std::clamp(reson_[1]+key_,0.f,127.f);}
};
}
