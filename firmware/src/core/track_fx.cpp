// SPDX-License-Identifier: GPL-3.0-only
// Control mappings adapted from MONO2K 95d5763 and Hortator 44c9ad4.
// Float DSP adaptation with DaisySP; not a bit-identical fixed-point port.
#include "track_fx.h"
#include "fast_math.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#ifndef MD_VOICE_TRIM
#define MD_VOICE_TRIM 0
#endif
namespace {
#include "../../vendor-src/mono2k/filter_tables.h"
#include "../../vendor-src/hortator/reson_tables.h"
constexpr float fs=44100.f,pi=3.14159265358979323846f;
float note_hz(float note){return 440.f*std::exp2((note-69)/12);}
float clamp(float v,float a,float b){return md::fast::clamp(v,a,b);}
float fourth(float v){const double d=v,e=d*d;return float(e*e);}   // d*d is exact
// Absolute logarithmic cutoff scale; endpoint bypass is handled separately.
__attribute__((always_inline)) inline float filter_hz(float value){return 20.f*md::fast::exp2(value*(std::log2(14700.f/20.f)/127.f));}
constexpr int chords[20][4]={{0,12,24,36},{0,7,12,19},{0,5,12,17},{0,4,7,12},{0,3,7,12},{0,2,7,12},{0,5,7,12},{0,3,6,12},{0,4,8,12},{0,4,7,9},{0,3,7,9},{0,4,7,11},{0,3,7,10},{0,4,7,10},{0,3,6,10},{0,3,6,9},{0,5,7,10},{0,4,7,14},{0,5,10,15},{0,1,2,3}};
}
namespace md {
void TrackFx::clear_resonator(){
    // Only the delay-based models write the line. Clear it on exit.
    if(model_>=1&&model_<=3)std::fill_n(line_,line_floats,0.f);
    std::fill_n(damp_,4,0);std::fill_n(apx_,4,0);std::fill_n(apy_,4,0);
    cached_model_=-1;write_=quiet_=0;peak_=0;ringing_=false;std::fill_n(lengths_,4,0);for(auto& f:modal_)f.Init();
    std::fill_n(my1_,8,0);std::fill_n(my2_,8,0);mx1_=mx2_=0;
}
void TrackFx::reset(){
    hp_.clear();lp_.clear();hp1_.state=lp1_.state=lp2_.state=0;
    cached_note_=-1;cached_env_=-1;clear_resonator();model_=fade_=stage_=0;clock_=0;envelope_=key_=0;note_=60;
    // The resonance and drive caches depend only on their knob values.
    envelope_delay_=0;hp_set_=lp_set_=-1;hp_bypass_=lp_bypass_=true;
    coefficients();resonator_coefficients();lp_warm_=false;
}
void TrackFx::trigger(int note){
    note_=note;envelope_=0;stage_=1;clock_=0;
    // Exponential 0..2000ms wait, quantized to the 16-sample control cadence.
    envelope_delay_=filter_[3]==0?0:unsigned(std::expm1(filter_[3]*std::log(2001.f)/127)*fs/16000+.5f);
}
void TrackFx::envelope_steps(){
    attack_step_=between(T_FATK_INC,filter_[4])/1073741824.f;decay_step_=between(T_FDEC_DEC,filter_[5])/1073741824.f;
}
void TrackFx::coefficients(){
    // MONO2K's envelope runs every 16 samples; preserve its measured time tables
    // independently of host chunks.
    {
        if(envelope_delay_)--envelope_delay_;
        else if(stage_==1){envelope_+=attack_step_;if(envelope_>=1){envelope_=1;stage_=2;}}
        else if(stage_==2)envelope_=fast::max(0.f,envelope_-decay_step_);
    }
    // The cutoffs do not depend on the trigger note.
    if(same(cached_filter_,filter_)&&cached_env_==envelope_)return;
    cached_filter_=filter_;cached_env_=envelope_;
    if(drive_index_!=filter_[7]){
        drive_index_=filter_[7];
        drive_amount_=filter_[7]/127.f;
        drive_gain_=1+15*drive_amount_*drive_amount_;
        drive_makeup_=1/std::sqrt(drive_gain_);
    }
    float depth=filter_[6]-64.f;
    float offset=7*depth*std::abs(depth)/256*envelope_;
    // One bipolar envelope translates both edges by the same log-frequency
    // amount. Clamp edges independently so open endpoints can sweep inward.
    float base=clamp(filter_[0]+offset,0,127);
    float top=clamp(filter_[0]+filter_[1]+offset,0,127);
    const bool was_hp=hp_bypass_,was_lp=lp_bypass_;
    hp_bypass_=base<=0;lp_bypass_=top>=127;
    hp_hz_=hp_bypass_?0:filter_hz(base);
    lp_hz_=lp_bypass_?fs*.5f:filter_hz(top);
    // A bypassed stage is not run. Re-engaging, the high-pass starts from rest
    // (it passes the step) and the low-pass from the steady state of the
    // current input (set in process_filter), so the edge does not click.
    if(was_hp&&!hp_bypass_){hp_.clear();hp1_.state=0;}
    if(was_lp&&!lp_bypass_)lp_warm_=true;
    // The MONO2K resonance tables specify reciprocal Q. DaisySP Svf's knob uses
    // a different damping law: invert it rather than map 0..127 linearly.
    // Resonance-only terms are computed once per RES value.
    if(res_index_!=filter_[2]){
        res_index_=filter_[2];
        float hk=between(T_HPK,filter_[2])/16777216.f,lk=between(T_LPK,filter_[2])/16777216.f;
        hp_root_=std::pow(fourth(clamp(1-hk*.5f,0,0.9999f)),.25f);
        lp_root_=std::pow(fourth(clamp(1-lk*.5f,0,0.9999f)),.25f);
        hp_scale_=std::exp2(between(T_HPC,filter_[2])/(96*256));lp_scale_=std::exp2(between(T_LPC,filter_[2])/(96*256));
        hp_set_=lp_set_=-1;
    }
    // DaisySP Svf::SetFreq and OnePole::SetFrequency, with fast sin/tan.
    auto svf=[](ChamberlinSvf& f,float hz,float root){
        const float fc=clamp(hz,1,fs/3);
        const float freq=2*fast::sin_quarter(.5f*fast::min(.25f,fc/(fs*2)));
        f.tune(freq,fast::min(2*(1-root),fast::min(2.f,2/freq-freq*.5f)));
    };
    auto pole=[](OnePoleLp& p,float normalized){p.set(fast::tan_pi(clamp(normalized,1/fs,.49f)));};
    if(!hp_bypass_&&hp_set_!=hp_hz_){
        hp_set_=hp_hz_;svf(hp_,hp_hz_*hp_scale_,hp_root_);pole(hp1_,hp_hz_*std::exp2(78.f/96)/fs);
    }
    if(!lp_bypass_&&lp_set_!=lp_hz_){
        lp_set_=lp_hz_;svf(lp_,lp_hz_*lp_scale_,lp_root_);pole(lp1_,lp_hz_*std::exp2(61.f/96)/fs);lp2_.gain=lp1_.gain;
    }
}
void TrackFx::resonator_coefficients(){
    // Full trigger-key tracking, with TUNE transposing relative to MIDI 60.
    key_=float(note_-60);
    if(model_==0)return;
    if(cached_model_==model_&&same(cached_reson_,reson_)&&cached_key_==key_)return;
    cached_model_=model_;cached_reson_=reson_;cached_key_=key_;
    float note=clamp(reson_[1]+key_,0,127),tone=reson_[4]/127.f,structure=reson_[5]/127.f;
    float t60=between(RS_T60_MS10,reson_[2])*.0001f;
    if(model_==4){
        // Hortator's mode series cut to its eight lowest modes (the top four are quiet
        // high partials; cut for Seed CPU), 10 ms..10 s T60, DaisySP's modal SVF.
        float stiff=structure<.25f?-(.25f-structure)*.25f:structure<.3f?0:structure<.9f?(structure-.3f)/.6f:1.5f-.5f*std::cos(pi*std::pow((structure-.9f)*10,2));
        float st=stiff,stretch=1,f0=note_hz(note)/fs/(1+stiff+stiff*(stiff<0?.93f:.98f));
        float bb=tone*(1-structure*.3f)*(1-reson_[2]/127.f*.3f),ql=bb*(2-bb)*.85f+.15f;
        float qcycle=pi*t60*fs/std::log(1000.f);
        for(int i=0;i<8;++i){float f=f0*(i+1)*stretch;
            freq_[i]=clamp(f,1e-6f,.499f);q_[i]=1+f*qcycle;
            // Hortator POS covers a quarter turn; high modes roll off at Nyquist.
            gain_[i]=f>=.499f?0:std::cos(2*pi*(reson_[6]/127.f*.25f)*i)*.25f*(1-2*f);
            stretch+=st;st*=st<0?.93f:.98f;qcycle*=ql;
        }
        for(int b=0;b<2;++b)modal_[b].Configure(freq_+b*4,q_+b*4,gain_+b*4);
        for(int i=0;i<8;++i){
            // The SVF's band-pass output (g ~ tan(pi f), r = 1/q) as one biquad:
            // g (1 - z^-2) / (a0 + 2 (g^2 - 1) z^-1 + (1 - r g + g^2) z^-2).
            // DaisySP's fasttan, as ResonatorSvf tunes the modes.
            const float f=freq_[i],f2=f*f,g=f*(pi+f2*(3.260e-01f*pi*pi*pi+1.823e-01f*pi*pi*pi*pi*pi*f2));
            const float r=1/q_[i],a0=1+r*g+g*g;
            mb_[i]=gain_[i]*g/a0;ma1_[i]=-2*(g*g-1)/a0;ma2_[i]=-(1-r*g+g*g)/a0;
        }
        return;
    }
    if(model_==3)note=std::max(note,48.f);
    damping_=between(RS_TONE_K,reson_[4])/32768.f;
    allpass_=model_==3?0:-between(RS_AP_MAX,note)/32768.f*structure;
    float compensation=(1-damping_)/damping_+(1-allpass_)/(1+allpass_);
    int count=model_==3?4:1,segment=model_==3?338:1352;
    for(int s=0;s<count;++s){
        from_lengths_[s]=lengths_[s];from_taps_[s]=taps_[s];
        float per=fs/note_hz(note+(model_==3?chords[int(reson_[5]*20/128)][s]:0));
        lengths_[s]=clamp((model_==2?per*.5f:per)-compensation,2,float(segment-2));
        gains_[s]=std::min(32700/32768.f,std::pow(.001f,(lengths_[s]+compensation)/(t60*fs)))*(model_==2?-1:1);
        taps_[s]=reson_[6]>0?std::floor(lengths_[s])*reson_[6]/256.f+1:0;
        if(from_lengths_[s]<2){from_lengths_[s]=lengths_[s];from_taps_[s]=taps_[s];}
    }
}
float TrackFx::resonator(float input,unsigned clock){
    if(model_==0)return input;
    const float amount=reson_[7]/64.f;
    const float excitation=fade_?0:input*amount*amount;
    float wet=0;
    if(model_==4){
        if(MD_VOICE_TRIM)modal_span(&excitation,&wet,1);
        else wet=modal_[0].ProcessCached(excitation)+modal_[1].ProcessCached(excitation);
    }
    else {
        // Same arithmetic as the plain form: ring indices wrap with one compare
        // (every offset is below one segment) and the 32-sample control ramp
        // position k/32 is a power-of-two multiply.
        const int count=model_==3?4:1,segment=model_==3?338:1352;
        const float ramp=float((clock&31u)+1)*(1.f/32);
        const int write=int(write_);
        for(int s=0;s<count;++s){
            auto* line=line_+s*segment;
            float length=from_lengths_[s]+(lengths_[s]-from_lengths_[s])*ramp;
            int li=int(length),rp=write-li;if(rp<0)rp+=segment;float fraction=length-li;
            const int before=rp==0?segment-1:rp-1;
            float delayed=line[rp]+(line[before]-line[rp])*fraction;
            damp_[s]+=(delayed-damp_[s])*damping_;
            float y=allpass_*(damp_[s]-apy_[s])+apx_[s];apy_[s]=y;apx_[s]=damp_[s];
            float value=clamp(excitation+y*gains_[s],-1,1);
            int tap=int(from_taps_[s]+(taps_[s]-from_taps_[s])*ramp);
            if(tap){int tp=write-tap;if(tp<0)tp+=segment;wet+=value-line[tp];}else wet+=value;
            line[write]=value;
        }
        write_=write+1==segment?0u:unsigned(write+1);
        if(count==4)wet*=.25f;
    }
    peak_=std::max(peak_,std::abs(wet));
    if(std::abs(wet)>=.001f)ringing_=true;
    if(fade_)wet*=float(fade_)*(1.f/32);
    float mix=reson_[3]/127.f;
    return input+(wet-input)*mix;
}
// resonator() for the delay models over one span (no model fade), with the
// state in locals: same arithmetic per sample.
template<int count> void TrackFx::delay_span(float* io,unsigned n){
    constexpr int segment=count==4?338:1352;
    const float amount=reson_[7]/64.f,gain=amount*amount,mix=reson_[3]/127.f,damping=damping_,allpass=allpass_;
    float damp[count],apx[count],apy[count],from_length[count],step_length[count],from_tap[count],step_tap[count],feedback[count];
    for(int s=0;s<count;++s){
        damp[s]=damp_[s];apx[s]=apx_[s];apy[s]=apy_[s];feedback[s]=gains_[s];
        from_length[s]=from_lengths_[s];step_length[s]=lengths_[s]-from_lengths_[s];
        from_tap[s]=from_taps_[s];step_tap[s]=taps_[s]-from_taps_[s];
    }
    int write=int(write_);float peak=peak_;bool ring=false;
    bool steady=true;
    for(int s=0;s<count;++s)steady&=step_length[s]==0&&step_tap[s]==0;
    if(steady){
        // Lengths and taps hold still: the same samples without the per-sample ramp.
        int li[count],tp[count];float fr[count];
        for(int s=0;s<count;++s){li[s]=int(from_length[s]);fr[s]=from_length[s]-li[s];tp[s]=int(from_tap[s]);}
        for(unsigned i=0;i<n;++i){
            const float input=io[i],excitation=input*gain;
            float wet=0;
            for(int s=0;s<count;++s){
                float* line=line_+s*segment;
                int rp=write-li[s];if(rp<0)rp+=segment;
                const int before=rp==0?segment-1:rp-1;
                const float delayed=line[rp]+(line[before]-line[rp])*fr[s];
                damp[s]+=(delayed-damp[s])*damping;
                const float y=allpass*(damp[s]-apy[s])+apx[s];apy[s]=y;apx[s]=damp[s];
                const float value=clamp(excitation+y*feedback[s],-1,1);
                if(tp[s]){int t=write-tp[s];if(t<0)t+=segment;wet+=value-line[t];}else wet+=value;
                line[write]=value;
            }
            write=write+1==segment?0:write+1;
            if(count==4)wet*=.25f;
            const float a=std::abs(wet);peak=std::max(peak,a);ring|=a>=.001f;
            io[i]=input+(wet-input)*mix;
        }
    }
    else for(unsigned i=0;i<n;++i){
        const float input=io[i],excitation=input*gain;
        const float ramp=float(((clock_+i)&31u)+1)*(1.f/32);
        float wet=0;
        for(int s=0;s<count;++s){
            float* line=line_+s*segment;
            const float length=from_length[s]+step_length[s]*ramp;
            const int li=int(length);int rp=write-li;if(rp<0)rp+=segment;const float fraction=length-li;
            const int before=rp==0?segment-1:rp-1;
            const float delayed=line[rp]+(line[before]-line[rp])*fraction;
            damp[s]+=(delayed-damp[s])*damping;
            const float y=allpass*(damp[s]-apy[s])+apx[s];apy[s]=y;apx[s]=damp[s];
            const float value=clamp(excitation+y*feedback[s],-1,1);
            const int tap=int(from_tap[s]+step_tap[s]*ramp);
            if(tap){int tp=write-tap;if(tp<0)tp+=segment;wet+=value-line[tp];}else wet+=value;
            line[write]=value;
        }
        write=write+1==segment?0:write+1;
        if(count==4)wet*=.25f;
        const float a=std::abs(wet);peak=std::max(peak,a);ring|=a>=.001f;
        io[i]=input+(wet-input)*mix;
    }
    for(int s=0;s<count;++s){damp_[s]=damp[s];apx_[s]=apx[s];apy_[s]=apy[s];}
    write_=unsigned(write);peak_=peak;if(ring)ringing_=true;
}
void TrackFx::modal_span(const float* excitation,float* wet,unsigned n){
    constexpr int modes=8;
    float y1[modes],y2[modes],b[modes],a1[modes],a2[modes];
    for(int m=0;m<modes;++m){y1[m]=my1_[m];y2[m]=my2_[m];b[m]=mb_[m];a1[m]=ma1_[m];a2[m]=ma2_[m];}
    float x1=mx1_,x2=mx2_;
    for(unsigned k=0;k<n;++k){
        const float x=excitation[k],d=x-x2;x2=x1;x1=x;
        float o=0;
#pragma GCC unroll 8
        for(int m=0;m<modes;++m){const float y=b[m]*d+a1[m]*y1[m]+a2[m]*y2[m];y2[m]=y1[m];y1[m]=y;o+=y;}
        wet[k]+=o;
    }
    for(int m=0;m<modes;++m){my1_[m]=y1[m];my2_[m]=y2[m];}
    mx1_=x1;mx2_=x2;
}
float TrackFx::process(float input){return process_filter(process_resonator(input));}
void TrackFx::control_step(){
    if(clock_%32==0){
        quiet_=peak_<.001f?quiet_+1:0;peak_=0;
        unsigned limit=model_==4?64:(model_==3?338:1352)/32+2;
        if(ringing_&&quiet_>limit){clear_resonator();}
        if(model_!=reson_[0]&&!fade_){if(model_==0||!ringing_){clear_resonator();model_=int(reson_[0]);}else fade_=32;}
        std::copy_n(lengths_,4,from_lengths_);std::copy_n(taps_,4,from_taps_);
        resonator_coefficients();
    }
    if(clock_%16==0)coefficients();
}
float TrackFx::process_resonator(float input){
    control_step();
    float value=resonator(input,clock_);
    if(fade_&&!--fade_){clear_resonator();model_=int(reson_[0]);resonator_coefficients();}
    return value;
}
float TrackFx::process_filter(float value){
    if(drive_amount_>0){
        float boosted=value*drive_gain_;
        float saturated=boosted/(1+std::abs(boosted))*drive_makeup_;
        value+=drive_amount_*(saturated-value);
    }
    // Neutral endpoints skip the whole HP/LP group, so BASE=0 / WIDTH=127 is
    // exactly transparent and costs nothing.
    if(!lp_bypass_){
        if(lp_warm_){lp_.low=value;lp_.band=0;lp1_.state=lp2_.state=value;lp_warm_=false;}
        value=lp2_.process(lp1_.process(lp_.process<false>(value)));
    }
    if(!hp_bypass_){const float high=hp_.process<true>(value);value=high-hp1_.process(high);}
    ++clock_;
    if(!std::isfinite(value)){reset();return 0;}
    return clamp(value,-8,8);
}
// Filter for one span with the stage state in locals; same arithmetic as
// process_filter. Returns the samples done: fewer than n only when the output
// went non-finite: then everything is reset as in process_filter and that
// sample is 0 (the rest of the span was already resonated with the old state).
template<bool drive,bool low,bool high> unsigned TrackFx::filter_span(float* io,unsigned n){
    ChamberlinSvf lp=lp_.registers(),hp=hp_.registers();OnePoleLp l1=lp1_,l2=lp2_,h1=hp1_;
    const float amount=drive_amount_,gain=drive_gain_,makeup=drive_makeup_;
    bool warm=low&&lp_warm_;if(low)lp_warm_=false;
    unsigned i=0;
    if constexpr(low&&high){
        // Both filters: the high-pass works on the previous sample while the
        // low-pass works on this one, so the FPU can overlap them. A bad
        // number is looked for once per span (n <= 16); the plain loop below
        // then repeats the span to find the sample.
        const auto first=[&](float value)__attribute__((always_inline)){
            if(drive){
                float boosted=value*gain;
                float saturated=boosted/(1+std::abs(boosted))*makeup;
                value+=amount*(saturated-value);
            }
            return value;
        };
        float dry[16];
        std::copy_n(io,n,dry);
        float value=first(io[0]),bad=0;
        if(warm){lp.low=value;lp.band=0;l1.state=l2.state=value;}
        float middle=l2.process(l1.process(lp.process<false>(value)));
        for(;i+1<n;++i){
            // ChamberlinSvf::process and OnePoleLp::process, interleaved by hand.
            const float previous=middle,in=first(io[i+1]);
            const float lin=in-lp.low,lband=lp.band,        hin=previous-hp.low,hband=hp.band;
            const float lout=lp.low+(lp.lo*lin+lp.lb*lband),hout=hp.ho*hin+hp.hb*hband;
            lp.band=lband+(lp.bu*lin+lp.bb*lband);          hp.band=hband+(hp.bu*hin+hp.bb*hband);
            const float v1=(lout-l1.state)*l1.gain,         w1=(hout-h1.state)*h1.gain;
            lp.low=lp.low+(lp.lu*lin+lp.bu*lband);          hp.low=hp.low+(hp.lu*hin+hp.bu*hband);
            const float y1=l1.state+v1,                     z1=h1.state+w1;
            l1.state=y1+v1;                                 h1.state=z1+w1;
            const float v2=(y1-l2.state)*l2.gain,           out=hout-z1;
            middle=l2.state+v2;l2.state=middle+v2;
            bad+=out*0.f;
            io[i]=clamp(out,-8,8);
        }
        const float h=hp.process<true>(middle),out=h-h1.process(h);
        bad+=out*0.f;
        io[i]=clamp(out,-8,8);++i;
        if(bad!=0.f){
            lp=lp_;hp=hp_;l1=lp1_;l2=lp2_;h1=hp1_;
            std::copy_n(dry,n,io);i=0;
        }else warm=false;
    }
    for(;i<n;++i){
        float value=io[i];
        if(drive){
            float boosted=value*gain;
            float saturated=boosted/(1+std::abs(boosted))*makeup;
            value+=amount*(saturated-value);
        }
        if(low){
            if(warm){lp.low=value;lp.band=0;l1.state=l2.state=value;warm=false;}
            value=l2.process(l1.process(lp.process<false>(value)));
        }
        if(high){const float h=hp.process<true>(value);value=h-h1.process(h);}
        if(!std::isfinite(value))break;
        io[i]=clamp(value,-8,8);
    }
    if(low){lp_.state(lp);lp1_.state=l1.state;lp2_.state=l2.state;}
    if(high){hp_.state(hp);hp1_.state=h1.state;}
    clock_+=i;
    if(i<n){reset();io[i]=0;++clock_;++i;}
    return i;
}
void TrackFx::process(float* io,unsigned n){
    while(n){
        control_step();
        const unsigned span=std::min(n,16u-(clock_&15u));
        if(model_==4&&!fade_){
            // MODAL without a model fade: the two mode batches run over the
            // span, then the per-sample tail of resonator() (peak, mix).
            const float amount=reson_[7]/64.f,mix=reson_[3]/127.f;
            float excitation[16],wet[16];
            for(unsigned i=0;i<span;++i){excitation[i]=io[i]*amount*amount;wet[i]=0;}
            if(MD_VOICE_TRIM)modal_span(excitation,wet,span);
            else{modal_[0].ProcessCachedAdd(excitation,wet,span);modal_[1].ProcessCachedAdd(excitation,wet,span);}
            float peak=peak_;bool ring=false;
            for(unsigned i=0;i<span;++i){
                const float w=wet[i],a=std::abs(w);
                peak=std::max(peak,a);ring|=a>=.001f;
                io[i]=io[i]+(w-io[i])*mix;
            }
            peak_=peak;if(ring)ringing_=true;
        }
        else if(model_!=0&&!fade_){if(model_==3)delay_span<4>(io,span);else delay_span<1>(io,span);}
        else if(model_!=0)for(unsigned i=0;i<span;++i){
            io[i]=resonator(io[i],clock_+i);
            if(fade_&&!--fade_){clear_resonator();model_=int(reson_[0]);resonator_coefficients();}
        }
        const int mode=(drive_amount_>0)*4+(!lp_bypass_)*2+(!hp_bypass_);
        unsigned done;
        switch(mode){
            case 0:done=filter_span<false,false,false>(io,span);break;
            case 1:done=filter_span<false,false,true>(io,span);break;
            case 2:done=filter_span<false,true,false>(io,span);break;
            case 3:done=filter_span<false,true,true>(io,span);break;
            case 4:done=filter_span<true,false,false>(io,span);break;
            case 5:done=filter_span<true,false,true>(io,span);break;
            case 6:done=filter_span<true,true,false>(io,span);break;
            default:done=filter_span<true,true,true>(io,span);break;
        }
        io+=done;n-=done;
    }
}
}
