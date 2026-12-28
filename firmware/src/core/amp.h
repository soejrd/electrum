// SPDX-License-Identifier: MIT
#pragma once
#include "fx_parameters.h"
#include "fast_math.h"
#include <algorithm>
#include <cmath>
namespace md {
// Audio-owner only. Envelope stages are explicitly gate aware; no allocation.
class Amp {
    FxSound values_=exact(amp_defaults);
    float level_=0,start_=0,phase_=0,progress_=0,attack_=1,decay_=1,curve_=1,freq_=2,increment_=2/44100.f,depth_=0,volume_=1;
    unsigned remaining_=0;
    int bpm_=0;bool configured_=false;
    int stage_=0;
    bool gated_=false;
    void enter(int stage){stage_=stage;progress_=0;start_=level_;}
    // Envelope curve; the default CURV (64) gives exponent 1, a straight line.
    // Other curves use fast::pow (x in [0,1], relative error ~1e-6).
    float shape(float x)const{return curve_==1?x:x<=0?0.f:fast::pow(x,curve_);}
public:
    float left=1,right=1;
    void reset(){level_=phase_=progress_=0;stage_=0;remaining_=0;gated_=false;}
    // Only the terms whose control changed are recomputed (same values as a
    // full recompute): LFO pan modulation calls this every 16 samples.
    void controls(const FxValues& v,int bpm){controls(exact(v),bpm);}
    MD_ROOMY_CODE void controls(const FxSound& v,int bpm){
        const bool all=!configured_||bpm!=bpm_;
        if(all||v[0]!=values_[0])attack_=v[0]==0?1:1.f/(44.1f*std::pow(10000.f,v[0]/127.f));
        if(all||v[1]!=values_[1])decay_=1.f/(220.5f*std::pow(4000.f,v[1]/127.f));
        if(all||v[3]!=values_[3])curve_=std::pow(4.f,(v[3]-64)/64.f);
        if(all||v[4]!=values_[4]){freq_=amp_frequency(v[4],bpm);increment_=freq_/44100.f;}
        depth_=v[5]/127.f;volume_=v[7]/127.f;
        if(all||v[6]!=values_[6]){
            float pan=std::clamp((v[6]-64)/63.f,-1.f,1.f);
            // Equal-power pan, unity per channel at centre (preserves old mix gain).
            left=std::sqrt(2.f)*std::cos((pan+1)*.7853981634f);right=std::sqrt(2.f)*std::sin((pan+1)*.7853981634f);
        }
        values_=v;bpm_=bpm;configured_=true;
    }
    void trigger(unsigned gate){level_=0;remaining_=gate;gated_=true;enter(1);}
    // Closed until the next trigger: process() gives exact zero and only the
    // tremolo phase would advance.
    bool idle()const{return stage_==0&&!gated_&&level_==0;}
    float process(float in){return step(in);}
    // Block form: n calls of process() on a local copy, so the state stays in
    // registers instead of being reloaded around every output store.
    // Without tremolo and with a straight envelope (the defaults) the decay and
    // idle stages run in short loops; every other case takes step().
    void process(float* io,unsigned n){
        if(depth_!=0||curve_!=1){Amp a=*this;for(unsigned i=0;i<n;++i)io[i]=a.step(io[i]);*this=a;return;}
        unsigned i=0;
        while(i<n){
            // Samples before the gate runs out; step() handles that sample.
            const unsigned count=gated_?std::min(n-i,remaining_):n-i;
            if(!count||(stage_!=0&&stage_!=3)){io[i]=step(io[i]);++i;continue;}
            const unsigned first=i,end=i+count;
            const float volume=volume_,increment=increment_;float phase=phase_;
            if(stage_==3){
                const float start=start_,decay=decay_;float progress=progress_,level=level_;bool done=false;
                while(i<end&&!done){
                    progress=fast::min(1.f,progress+decay);level=start*(1-progress);
                    io[i]=io[i]*level*volume;++i;
                    phase+=increment;phase-=fast::floor(phase);
                    done=progress>=1;
                }
                progress_=progress;level_=level;
                if(gated_)remaining_-=i-first;
                phase_=phase;
                if(done){if(values_[2]==2&&gated_)enter(1);else stage_=0;}
            }else{
                const float level=level_;
                for(;i<end;++i){io[i]=io[i]*level*volume;phase+=increment;phase-=fast::floor(phase);}
                if(gated_)remaining_-=i-first;
                phase_=phase;
            }
        }
    }
private:
#if defined(__GNUC__)
    __attribute__((always_inline))
#endif
    inline float step(float in){
        if(gated_&&remaining_--==0){gated_=false;if(values_[2]!=0)enter(3);}
        if(stage_==1){progress_=std::min(1.f,progress_+attack_);level_=start_+(1-start_)*shape(progress_);if(progress_>=1)enter(values_[2]==1&&gated_?2:3);}
        else if(stage_==2){if(values_[2]!=1||!gated_)enter(3);}
        else if(stage_==3){progress_=std::min(1.f,progress_+decay_);level_=start_*shape(1-progress_);if(progress_>=1){if(values_[2]==2&&gated_)enter(1);else stage_=0;}}
        // The tremolo phase always advances so a later depth change stays in phase,
        // but the sine is only evaluated when it is heard (default depth 0 gives
        // exactly 1 either way). The increment is below one turn, so one
        // subtraction wraps it.
        float gain=1;
        if(depth_!=0)gain=1-depth_+depth_*fast::sin_turns(phase_);
        phase_+=increment_;if(phase_>=1)phase_-=1;
        return in*level_*volume_*gain;
    }
public:
};
}
