// SPDX-License-Identifier: MIT
#pragma once
#include "fx_parameters.h"
#include "fast_math.h"
#include <cstdint>
#include <vector>
namespace md {
// All storage is prepared at construction. Audio processing never allocates.
class TrackInsert {
    // Chain inside the insert: SRR -> BITS -> DRIVE(type, bias) -> TONE.
    float held_=0; unsigned remaining_=0,period_=1;float gain_=1,norm_=1,bias_=0,levels_=0,inv_levels_=0,tone_norm_=1;
    bool drive_=false,tone_on_=false; int type_=0;
    float lp_=0,prev_=0,tone_lp_=0,tone_a_=1,tone_g_=0,bias_dc_=0;
    static constexpr float rate=44100.f;
    static float curve(int type,float y){
        float a=std::abs(y);
        switch(type){
        // tanh and exp via fast_math.h (absolute error < 3e-7).
        case 0:return fast::tanh(y);                                  // SOFT: rounded, odd harmonics
        case 1:{float z=2*y+.3f*y*a;return fast::tanh(z)*.8f;}          // SCRM: biased tube-like scream
        case 2:return 1.6f*y/std::sqrt(1+2.56f*y*y);                    // DIST: algebraic, tighter than SOFT
        case 3:return std::copysign(1-fast::exp(-3*a),y);               // FUZZ: exponential, gated feel
        case 4:{float f=y+1;f-=4*float(int(f*.25f));if(f<0)f+=4;return 1-std::abs(f-2);} // FOLD: (y+1) mod 4
        default:return std::clamp(y,-1.f,1.f);                          // HARD
        }
    }
    float shape(float y)const{return curve(type_,y);}
public:
    void reset(){held_=0;remaining_=0;lp_=prev_=tone_lp_=0;}
    void controls(const FxValues& v){
        period_=v[0]?1+unsigned(v[0]*v[0]/127):1;
        drive_=v[1]!=0;gain_=1+15*v[1]/127.f;norm_=1/std::sqrt(gain_);
        bias_=(v[2]-64)/64.f*.8f;
        type_=std::clamp(v[6],0,5);
        bias_dc_=shape(bias_);
        levels_=v[7]?std::exp2(std::max(1.f,15-13*v[7]/127.f)):0;   // v 1..127 = 15..2 bits of magnitude
        inv_levels_=levels_>0?1/levels_:0;
        int t=v[5]-64;tone_on_=t!=0;
        if(t<0){float fc=20000.f*std::pow(.02f,-t/64.f);tone_a_=1-std::exp(-6.2831853f*fc/rate);tone_g_=0;}
        else{tone_a_=1-std::exp(-6.2831853f*1000.f/rate);tone_g_=t/64.f*2;}
        tone_norm_=1/(1+tone_g_*.5f);
        tone_dark_=t<0;
    }
    float reduce(float x){
        if(period_>1){if(!remaining_){held_=x;remaining_=period_;}--remaining_;x=held_;}
        else {held_=x;remaining_=0;}
        if(levels_>0)x=std::round(x*levels_)*inv_levels_;
        return x;
    }
    float distort(float x){
        if(drive_){
            // 2x oversampling (linear interpolation, averaged) keeps the clipper from folding hard into aliasing.
            float mid=.5f*(prev_+x);prev_=x;
            float a=(shape(mid*gain_+bias_)-bias_dc_)*norm_,b=(shape(x*gain_+bias_)-bias_dc_)*norm_;
            x=.5f*(a+b);
        }
        if(tone_on_){
            tone_lp_+=tone_a_*(x-tone_lp_);
            x=tone_dark_?tone_lp_:(x+tone_g_*(x-tone_lp_))*tone_norm_;
        }
        return x;
    }
    float process(float x){return distort(reduce(x));}
    // Block form of process(): same arithmetic, with the drive type chosen
    // once per block instead of per sample. controls() only between blocks.
    void process(float* io,unsigned n){
        // SRR and BITS off (the usual case): reduce() only tracks the input.
        if(period_>1||levels_>0)for(unsigned i=0;i<n;++i)io[i]=reduce(io[i]);
        else if(n){held_=io[n-1];remaining_=0;}
        if(drive_){
            switch(type_){
            case 0:drive_block<0>(io,n);break;
            case 1:drive_block<1>(io,n);break;
            case 2:drive_block<2>(io,n);break;
            case 3:drive_block<3>(io,n);break;
            case 4:drive_block<4>(io,n);break;
            default:drive_block<5>(io,n);break;
            }
        }
        if(tone_on_){
            float lp=tone_lp_;
            if(tone_dark_)for(unsigned i=0;i<n;++i){lp+=tone_a_*(io[i]-lp);io[i]=lp;}
            else for(unsigned i=0;i<n;++i){const float x=io[i];lp+=tone_a_*(x-lp);io[i]=(x+tone_g_*(x-lp))*tone_norm_;}
            tone_lp_=lp;
        }
    }
private:
    template<int type> void drive_block(float* io,unsigned n){
        const float gain=gain_,bias=bias_,dc=bias_dc_,norm=norm_;float prev=prev_;
        for(unsigned i=0;i<n;++i){
            const float x=io[i],mid=.5f*(prev+x);prev=x;
            float a=(curve(type,mid*gain+bias)-dc)*norm,b=(curve(type,x*gain+bias)-dc)*norm;
            io[i]=.5f*(a+b);
        }
        prev_=prev;
    }
    bool tone_dark_=false;
};

class Lfo {
    // Phase in fixed point: one cycle = 2^40 (increment error < 5e-5 relative at
    // the slowest rate). Integer steps keep double-precision math off the
    // Seed's per-sample path; the wave converts the top 32 bits to float.
    static constexpr int64_t one=int64_t(1)<<40;
    FxValues values_=lfo_defaults;
    int64_t phase_=0,increment_=0;uint64_t travel_=0;
    float held_=0,random_value_=0,previous_random_=0,fade_=1,fade_delta_=0;
    uint32_t random_=1; bool active_=true;
    // tick() only counts samples; the steps are applied when the value is
    // read (the instrument reads LFOs every 16 samples). In the free-running
    // modes the integer phase makes a multi-sample step exact.
    uint32_t pending_=0;float last_=0;
    bool ticked_=false,last_valid_=false;
    float next_random(){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return float(random_>>8)/8388608.f-1;}
    static float turns(int64_t phase){return float(uint32_t(uint64_t(phase)>>8))*(1.f/4294967296.f);}
    float wave_at(int64_t phase,float previous,float random)const{
        float p=turns(phase);
        switch(values_[4]){
        case 1:return fast::sin_turns(p);
        case 2:return p<.5f?1.f:-1.f;
        case 3:return 1-2*p;
        case 4:return std::exp(-6*p);
        case 5:return p;
        case 6:{float slew=values_[5]/127.f;float blend=slew>0?std::min(1.f,p/slew):1.f;return previous+(random-previous)*blend;}
        default:return 1-4*std::abs(p-.25f-(p>=.75f?1.f:0.f));   // p in [0,1): floor(p+.25)
        }
    }
    float wave()const{return wave_at(phase_,previous_random_,random_value_);}
    int64_t start()const{return values_[4]==6?0:int64_t(values_[5])<<33;}   // SPH/128 of a cycle
    void step(){
        if(active_){
            int64_t next=phase_+increment_;if(next<0||next>=one){previous_random_=random_value_;random_value_=next_random();}
            travel_+=uint64_t(increment_<0?-increment_:increment_);
            if((values_[6]==3&&travel_>=uint64_t(one))||(values_[6]==4&&travel_>=uint64_t(one/2))){
                const int64_t limit=values_[6]==3?one:one/2;
                next=start()+(increment_<0?-limit:limit);active_=false;
            }
            // |increment| < one, so next is in (-one,2*one): one step wraps it.
            phase_=next<0?next+one:next>=one?next-one:next;
            if(!active_&&phase_==0&&increment_>0)phase_=one-1;   // hold just below a full cycle
        }
        fade_=std::clamp(fade_+fade_delta_,0.f,1.f);
    }
    void advance(uint32_t n){
        while(n&&active_&&values_[6]<3){
            // At most one wrap in 16 steps: |increment| < one/32.
            const uint32_t k=n<16u?n:16u;
            int64_t next=phase_+int64_t(k)*increment_;
            if(next<0||next>=one){previous_random_=random_value_;random_value_=next_random();next=next<0?next+one:next-one;}
            phase_=next;travel_+=uint64_t(increment_<0?-increment_:increment_)*k;
            if(fade_delta_!=0)for(uint32_t i=0;i<k;++i)fade_=std::clamp(fade_+fade_delta_,0.f,1.f);
            n-=k;
        }
        while(n--)step();
    }
    // Apply the pending samples; last_ becomes the value of the final one.
    void catch_up(){
        if(!pending_)return;
        advance(pending_-1);pending_=0;
        const float value=values_[6]==2?held_:wave();
        step();
        last_=value*fade_*(values_[7]-64);last_valid_=true;
    }
    // Keep last() equal to the ticked value across control changes and triggers.
    void freeze(){catch_up();}
public:
    void reset(unsigned seed=1){phase_=0;travel_=0;held_=0;fade_=1;active_=values_[6]<3;random_=seed?seed:1;previous_random_=random_value_=next_random();ticked_=last_valid_=false;pending_=0;}
    void controls(const FxValues& v,int bpm){
        freeze();
        if(v[6]!=values_[6])active_=v[6]<3;
        values_=v;int speed=v[0]-64;
        increment_=int64_t(std::llround(double(speed)*(1u<<(v[1]%12))*(v[1]<12?bpm:120)/(60.0*512*44100)*double(one)));
        int f=v[2]-64;float seconds=.01f*std::pow(1000.f,std::abs(f)/64.f);
        fade_delta_=f?float((f<0?1:-1)/(seconds*44100)):0;
        if(!f)fade_=1;
    }
    void trigger(){
        freeze();
        int mode=values_[6];if(mode==1||mode==3||mode==4){phase_=start();travel_=0;active_=true;}
        if(mode==2)held_=wave();
        fade_=values_[2]<64?0:1;
    }
    float process(){
        catch_up();
        float value=values_[6]==2?held_:wave();
        step();
        return value*fade_*(values_[7]-64);
    }
    // Advance samples without evaluating the wave; last() returns what
    // process() would have returned for that sample (0 before the first tick).
    void tick(unsigned samples=1){pending_+=samples;ticked_|=samples!=0;}
    float last(){catch_up();return ticked_&&last_valid_?last_:0.f;}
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
    // Per-control factors, computed in controls() with the same float
    // expressions process() used per sample (output is bit identical).
    bool ping_pong_=false;
    float delay_feedback_=0,width_=0,width_left_=1,width_right_=1,delay_volume_=1,delay_to_reverb_=0,reverb_width_=0,reverb_volume_=1;
    static unsigned wrap(unsigned i,unsigned n){return i>=n?i-n:i;}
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
        ping_pong_=delay[1]!=0;delay_feedback_=.97f*delay[3]/127.f;
        width_=std::clamp((delay[2]-64)/63.f,-1.f,1.f);width_left_=std::sqrt(1-width_);width_right_=std::sqrt(1+width_);
        delay_volume_=delay[7]/100.f;delay_to_reverb_=float(delay[6]);reverb_width_=float(reverb[6]);reverb_volume_=reverb[7]/100.f;
    }
    void process(float dl,float dr,float rl,float rr,float& delay_l,float& delay_r,float& reverb_l,float& reverb_r){
        const unsigned size=unsigned(dl_.size()),pre_size=unsigned(pre_l_.size());
        unsigned read=wrap(position_+size-delay_,size);
        float wet_l=delay_tone_.process(dl_[read],0),wet_r=delay_tone_.process(dr_[read],1);
        dl_[position_]=std::clamp(dl+(ping_pong_?wet_r:wet_l)*delay_feedback_,-8.f,8.f);
        dr_[position_]=std::clamp(dr+(ping_pong_?wet_l:wet_r)*delay_feedback_,-8.f,8.f);
        position_=wrap(position_+1,size);
        float mid=(wet_l+wet_r)*.5f;
        if(ping_pong_){float side=(wet_l-wet_r)*.5f*width_;delay_l=mid+side;delay_r=mid-side;}
        else {delay_l=mid*width_left_;delay_r=mid*width_right_;}
        delay_l*=delay_volume_;delay_r*=delay_volume_;
        rl+=delay_l*delay_to_reverb_/127.f;rr+=delay_r*delay_to_reverb_/127.f;
        rl=reverb_tone_.process(rl,0);rr=reverb_tone_.process(rr,1);
        pre_l_[pre_position_]=rl;pre_r_[pre_position_]=rr;
        unsigned pre_read=wrap(pre_position_+pre_size-predelay_,pre_size);rl=pre_l_[pre_read];rr=pre_r_[pre_read];pre_position_=wrap(pre_position_+1,pre_size);
        float a[4];for(int i=0;i<4;++i){float v=lines_[i][positions_[i]];damp_[i]+=shelf_*(v-damp_[i]);a[i]=damp_[i]+(v-damp_[i])*shelf_gain_;}
        float h[4]={(a[0]+a[1]+a[2]+a[3])*.5f,(a[0]-a[1]+a[2]-a[3])*.5f,(a[0]+a[1]-a[2]-a[3])*.5f,(a[0]-a[1]-a[2]+a[3])*.5f};
        for(int i=0;i<4;++i){lines_[i][positions_[i]]=std::clamp((i%2?rr:rl)*.25f+h[i]*feedback_[i],-8.f,8.f);positions_[i]=wrap(positions_[i]+1,unsigned(lines_[i].size()));}
        float left=(a[0]+a[2])*.7f,right=(a[1]+a[3])*.7f;mid=(left+right)*.5f;
        float side=(left-right)*.5f*reverb_width_/127.f;
        reverb_l=(mid+side)*reverb_volume_;reverb_r=(mid-side)*reverb_volume_;
    }
};

class MasterProcessor {
    float envelope_=0,filtered_=0,attack_=0,release_=0,threshold_=1,ratio_=2,makeup_=1,mix_=0,filter_=0,coefficient_=0,inv_threshold_=1,exponent_=-.5f;
    TrackInsert drive_,drive_right_; // the insert keeps per-channel state
public:
    void reset(){envelope_=filtered_=0;drive_.reset();drive_right_.reset();}
    void controls(const FxValues& master,const FxValues& comp){
        drive_.controls(FxValues{{0,master[1],64,0,0,64,0,0}});drive_right_=drive_;
        threshold_=std::pow(10.f,(-60+60*comp[0]/127.f)/20);
        attack_=std::exp(-1.f/(44100*.0001f*std::pow(1000.f,comp[1]/127.f)));
        release_=std::exp(-1.f/(44100*.01f*std::pow(300.f,comp[2]/127.f)));
        constexpr float ratios[]={1.5f,2,3,4,6,8,16,20};ratio_=ratios[comp[4]];
        inv_threshold_=1/threshold_;exponent_=1/ratio_-1;
        makeup_=std::pow(10.f,24*comp[3]/127.f/20);mix_=comp[7]/127.f;
        filter_=float(comp[6]-64);coefficient_=1-std::exp(-6.2831853f*(20*std::pow(500.f,std::abs(filter_)/64))/44100);
    }
    void process(float& l,float& r,float sidechain,bool external){
        l=drive_.process(l);r=drive_right_.process(r);
        compress(l,r,sidechain,external);
    }
    // Stereo bus with internal detection. Drive is independent per channel.
    void process(float* l,float* r,unsigned frames){
        drive_.process(l,frames);
        drive_right_.process(r,frames);
        for(unsigned i=0;i<frames;++i)compress(l[i],r[i],0,false);
    }
private:
    void compress(float& l,float& r,float sidechain,bool external){
        float detector=external?sidechain:std::max(std::abs(l),std::abs(r));
        if(filter_){filtered_+=coefficient_*(detector-filtered_);detector=filter_<0?filtered_:detector-filtered_;}
        detector=std::abs(detector);float c=detector>envelope_?attack_:release_;envelope_=detector+c*(envelope_-detector);
        if(mix_==0)return; // keep detector history for later automation
        // Above threshold: (env/threshold)^(1/ratio-1) via fast::pow (relative error ~1e-6).
        float gain=envelope_>threshold_?fast::pow(envelope_*inv_threshold_,exponent_):1;
        float blend=1-mix_+mix_*gain*makeup_;l*=blend;r*=blend;
    }
};
}
