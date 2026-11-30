// SPDX-License-Identifier: MIT
#pragma once
#include "fx_parameters.h"
#include <cstdint>
#include <vector>
namespace md {
// All storage is prepared at construction. Audio processing never allocates.
class TrackInsert {
    // Chain inside the insert: SRR -> BITS -> DRIVE(type, bias) -> TONE.
    float held_=0; unsigned remaining_=0,period_=1;float gain_=1,bias_=0,levels_=0;
    bool drive_=false,tone_on_=false; int type_=0;
    float lp_=0,prev_=0,tone_lp_=0,tone_a_=1,tone_g_=0,bias_dc_=0;
    static constexpr float rate=44100.f;
    static float curve(int type,float y){
        float a=std::abs(y);
        switch(type){
        case 0:return std::tanh(y);                                   // SOFT: rounded, odd harmonics
        case 1:{float z=2*y+.3f*y*a;return std::tanh(z)*.8f;}           // SCRM: biased tube-like scream
        case 2:return 1.6f*y/std::sqrt(1+2.56f*y*y);                    // DIST: algebraic, tighter than SOFT
        case 3:return std::copysign(1-std::exp(-3*a),y);                // FUZZ: exponential, gated feel
        case 4:{float f=float(std::fmod(double(y)+1,4));if(f<0)f+=4;return 1-std::abs(f-2);} // FOLD
        default:return std::clamp(y,-1.f,1.f);                          // HARD
        }
    }
    float shape(float y)const{return curve(type_,y);}
public:
    void reset(){held_=0;remaining_=0;lp_=prev_=tone_lp_=0;}
    void controls(const FxValues& v){
        period_=v[0]?1+unsigned(v[0]*v[0]/127):1;
        drive_=v[1]!=0;gain_=1+15*v[1]/127.f;
        bias_=(v[2]-64)/64.f*.8f;
        type_=std::clamp(v[6],0,5);
        bias_dc_=shape(bias_);
        levels_=v[7]?std::exp2(std::max(1.f,15-13*v[7]/127.f)):0;   // v 1..127 = 15..2 bits of magnitude
        int t=v[5]-64;tone_on_=t!=0;
        if(t<0){float fc=20000.f*std::pow(.02f,-t/64.f);tone_a_=1-std::exp(-6.2831853f*fc/rate);tone_g_=0;}
        else{tone_a_=1-std::exp(-6.2831853f*1000.f/rate);tone_g_=t/64.f*2;}
        tone_dark_=t<0;
    }
    float reduce(float x){
        if(period_>1){if(!remaining_){held_=x;remaining_=period_;}--remaining_;x=held_;}
        else {held_=x;remaining_=0;}
        if(levels_>0)x=std::round(x*levels_)/levels_;
        return x;
    }
    float distort(float x){
        if(drive_){
            // 2x oversampling (linear interpolation, averaged) keeps the clipper from folding hard into aliasing.
            float mid=.5f*(prev_+x);prev_=x;
            float norm=1/std::sqrt(gain_);
            float a=(shape(mid*gain_+bias_)-bias_dc_)*norm,b=(shape(x*gain_+bias_)-bias_dc_)*norm;
            x=.5f*(a+b);
        }
        if(tone_on_){
            tone_lp_+=tone_a_*(x-tone_lp_);
            x=tone_dark_?tone_lp_:(x+tone_g_*(x-tone_lp_))/(1+tone_g_*.5f);
        }
        return x;
    }
    float process(float x){return distort(reduce(x));}
private:
    bool tone_dark_=false;
};

class Lfo {
    FxValues values_=lfo_defaults;
    double phase_=0,increment_=0,travel_=0;
    float held_=0,random_value_=0,previous_random_=0,fade_=1,fade_delta_=0;
    uint32_t random_=1; bool active_=true;
    float next_random(){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return float(random_>>8)/8388608.f-1;}
    float wave()const{
        float p=float(phase_);
        switch(values_[4]){
        case 1:return std::sin(p*6.283185307f);
        case 2:return p<.5f?1.f:-1.f;
        case 3:return 1-2*p;
        case 4:return std::exp(-6*p);
        case 5:return p;
        case 6:{float slew=values_[5]/127.f;float blend=slew>0?std::min(1.f,p/slew):1.f;return previous_random_+(random_value_-previous_random_)*blend;}
        default:return 1-4*std::abs(p-.25f-std::floor(p+.25f));
        }
    }
public:
    void reset(unsigned seed=1){phase_=travel_=0;held_=0;fade_=1;active_=values_[6]<3;random_=seed?seed:1;previous_random_=random_value_=next_random();}
    void controls(const FxValues& v,int bpm){
        if(v[6]!=values_[6])active_=v[6]<3;
        values_=v;int speed=v[0]-64;
        increment_=double(speed)*(1u<<(v[1]%12))*(v[1]<12?bpm:120)/(60.0*512*44100);
        int f=v[2]-64;float seconds=.01f*std::pow(1000.f,std::abs(f)/64.f);
        fade_delta_=f?float((f<0?1:-1)/(seconds*44100)):0;
        if(!f)fade_=1;
    }
    void trigger(){
        int mode=values_[6];if(mode==1||mode==3||mode==4){phase_=values_[4]==6?0:values_[5]/128.0;travel_=0;active_=true;}
        if(mode==2)held_=wave();
        fade_=values_[2]<64?0:1;
    }
    float process(){
        float value=values_[6]==2?held_:wave();
        if(active_){
            double next=phase_+increment_;if(next<0||next>=1){previous_random_=random_value_;random_value_=next_random();}
            travel_+=std::abs(increment_);
            if((values_[6]==3&&travel_>=1)||(values_[6]==4&&travel_>=.5)){
                double limit=values_[6]==3?1:.5;double start=values_[4]==6?0:values_[5]/128.0;
                next=start+(increment_<0?-limit:limit);active_=false;
            }
            phase_=next-std::floor(next);
            if(!active_&&phase_==0&&increment_>0)phase_=1;
        }
        fade_=std::clamp(fade_+fade_delta_,0.f,1.f);
        return value*fade_*(values_[7]-64);
    }
};

// Shared buses. All delay and predelay capacity is allocated before playback.
class StereoTone {
    float hp_[2]{},lp_[2]{},hc_=0,lc_=1;bool high_open_=true,low_open_=true;
public:
    void reset(){std::fill_n(hp_,2,0);std::fill_n(lp_,2,0);}
    void controls(int hp,int lp){
        high_open_=hp==0;low_open_=lp==127;
        auto coefficient=[](int v){return 1-std::exp(-6.2831853f*(20*std::pow(1000.f,v/127.f))/44100);};
        hc_=coefficient(hp);lc_=coefficient(lp);
    }
    float process(float x,int channel){hp_[channel]+=hc_*(x-hp_[channel]);if(!high_open_)x-=hp_[channel];lp_[channel]+=lc_*(x-lp_[channel]);return low_open_?x:lp_[channel];}
};
class SendBus {
    std::vector<float> dl_,dr_,pre_l_,pre_r_;
    std::array<std::vector<float>,4> lines_;
    std::array<unsigned,4> positions_{};
    std::array<float,4> damp_{},feedback_{};
    StereoTone delay_tone_,reverb_tone_;
    FxValues delay_values_=delay_defaults,reverb_values_=reverb_defaults;
    unsigned position_=0,pre_position_=0,delay_=16538,predelay_=0;
    float shelf_=0,shelf_gain_=1;
public:
    SendBus():dl_(352801),dr_(352801),pre_l_(11026),pre_r_(11026){int sizes[]={1499,1601,1867,1999};for(int i=0;i<4;++i)lines_[i].resize(sizes[i]);controls(delay_defaults,reverb_defaults,120);}
    void reset(){
        for(auto* l:{&dl_,&dr_,&pre_l_,&pre_r_})std::fill(l->begin(),l->end(),0);
        for(auto& l:lines_)std::fill(l.begin(),l.end(),0);
        positions_={};damp_={};position_=pre_position_=0;delay_tone_.reset();reverb_tone_.reset();
    }
    void tempo(int bpm){controls(delay_values_,reverb_values_,bpm);}
    void controls(const FxValues& delay,const FxValues& reverb,int bpm){
        delay_values_=delay;reverb_values_=reverb;
        delay_=std::clamp(unsigned(std::lround(44100.*60/bpm*delay[0]/32.)),1u,unsigned(dl_.size()-1));
        predelay_=unsigned(std::lround(11025.f*reverb[0]/127.f));
        delay_tone_.controls(delay[4],delay[5]);reverb_tone_.controls(reverb[4],reverb[5]);
        shelf_=1-std::exp(-6.2831853f*(200*std::pow(80.f,reverb[2]/127.f))/44100);
        shelf_gain_=.05f+.95f*reverb[3]/127.f;
        float t60=.1f*std::pow(100.f,reverb[1]/127.f);
        for(int i=0;i<4;++i)feedback_[i]=std::pow(.001f,lines_[i].size()/(t60*44100));
    }
    void process(float dl,float dr,float rl,float rr,float& delay_l,float& delay_r,float& reverb_l,float& reverb_r){
        unsigned read=(position_+dl_.size()-delay_)%dl_.size();
        float wet_l=delay_tone_.process(dl_[read],0),wet_r=delay_tone_.process(dr_[read],1);
        float feedback=.97f*delay_values_[3]/127.f;
        dl_[position_]=std::clamp(dl+(delay_values_[1]?wet_r:wet_l)*feedback,-8.f,8.f);
        dr_[position_]=std::clamp(dr+(delay_values_[1]?wet_l:wet_r)*feedback,-8.f,8.f);
        position_=(position_+1)%dl_.size();
        float mid=(wet_l+wet_r)*.5f,width=std::clamp((delay_values_[2]-64)/63.f,-1.f,1.f);
        if(delay_values_[1]){float side=(wet_l-wet_r)*.5f*width;delay_l=mid+side;delay_r=mid-side;}
        else {delay_l=mid*std::sqrt(1-width);delay_r=mid*std::sqrt(1+width);}
        delay_l*=delay_values_[7]/100.f;delay_r*=delay_values_[7]/100.f;
        rl+=delay_l*delay_values_[6]/127.f;rr+=delay_r*delay_values_[6]/127.f;
        rl=reverb_tone_.process(rl,0);rr=reverb_tone_.process(rr,1);
        pre_l_[pre_position_]=rl;pre_r_[pre_position_]=rr;
        unsigned pre_read=(pre_position_+pre_l_.size()-predelay_)%pre_l_.size();rl=pre_l_[pre_read];rr=pre_r_[pre_read];pre_position_=(pre_position_+1)%pre_l_.size();
        float a[4];for(int i=0;i<4;++i){float v=lines_[i][positions_[i]];damp_[i]+=shelf_*(v-damp_[i]);a[i]=damp_[i]+(v-damp_[i])*shelf_gain_;}
        float h[4]={(a[0]+a[1]+a[2]+a[3])*.5f,(a[0]-a[1]+a[2]-a[3])*.5f,(a[0]+a[1]-a[2]-a[3])*.5f,(a[0]-a[1]-a[2]+a[3])*.5f};
        for(int i=0;i<4;++i){lines_[i][positions_[i]]=std::clamp((i%2?rr:rl)*.25f+h[i]*feedback_[i],-8.f,8.f);positions_[i]=(positions_[i]+1)%lines_[i].size();}
        float left=(a[0]+a[2])*.7f,right=(a[1]+a[3])*.7f;mid=(left+right)*.5f;
        float side=(left-right)*.5f*reverb_values_[6]/127.f,volume=reverb_values_[7]/100.f;
        reverb_l=(mid+side)*volume;reverb_r=(mid-side)*volume;
    }
};

class MasterProcessor {
    float envelope_=0,filtered_=0,attack_=0,release_=0,threshold_=1,ratio_=2,makeup_=1,mix_=0,filter_=0,coefficient_=0;
    TrackInsert drive_,drive_right_; // the insert keeps per-channel state
public:
    void reset(){envelope_=filtered_=0;drive_.reset();drive_right_.reset();}
    void controls(const FxValues& master,const FxValues& comp){
        drive_.controls(FxValues{{0,master[1],64,0,0,64,0,0}});drive_right_=drive_;
        threshold_=std::pow(10.f,(-60+60*comp[0]/127.f)/20);
        attack_=std::exp(-1.f/(44100*.0001f*std::pow(1000.f,comp[1]/127.f)));
        release_=std::exp(-1.f/(44100*.01f*std::pow(300.f,comp[2]/127.f)));
        constexpr float ratios[]={1.5f,2,3,4,6,8,16,20};ratio_=ratios[comp[4]];
        makeup_=std::pow(10.f,24*comp[3]/127.f/20);mix_=comp[7]/127.f;
        filter_=float(comp[6]-64);coefficient_=1-std::exp(-6.2831853f*(20*std::pow(500.f,std::abs(filter_)/64))/44100);
    }
    void process(float& l,float& r,float sidechain,bool external){
        l=drive_.process(l);r=drive_right_.process(r);
        float detector=external?sidechain:std::max(std::abs(l),std::abs(r));
        if(filter_){filtered_+=coefficient_*(detector-filtered_);detector=filter_<0?filtered_:detector-filtered_;}
        detector=std::abs(detector);float c=detector>envelope_?attack_:release_;envelope_=detector+c*(envelope_-detector);
        float gain=envelope_>threshold_?std::pow(envelope_/threshold_,1/ratio_-1):1;
        float blend=1-mix_+mix_*gain*makeup_;l*=blend;r*=blend;
    }
};
}
