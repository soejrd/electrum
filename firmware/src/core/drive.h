// SPDX-License-Identifier: MIT
#pragma once
// Candidate drive types for the track FX page, to be compared by ear with TrackInsert (mix_fx.h). Not used by the
// instrument yet. One track: tone split before the clipper, the clipper at twice the sample rate with first-order
// antiderivative anti-aliasing (the mean of the curve between two samples), tone split after it, level from a measured
// table. The sound comes out 3.25 samples later.
// No library calls: the listening page builds this for the browser as it is (simulator/drive-ab).
#include "fast_math.h"
namespace md {
class Drive {
public:
    enum Type { Soft, Scream, Dist, Fuzz, Fold, Hard, types };
    struct Shape {
        float pre_hz,pre_low,pre_high;       // gains below and above the split, before the clipper
        float least,most;                    // gain at DRIVE 1 and 127
        float post_hz,post_high;             // gain above the split, after the clipper
        float clean;                         // input added after the clipper
    };
    static constexpr Shape shapes[types]={
        {1500,1.f,1.7f, .8f,12.f, 1500,.59f, 0},      // SOFT: tape, the highs saturate first and are turned back after
        {720,0.f,1.f, 6.f,60.f, 3000,.35f, 1.6f},      // SCRM: only the mids clip, the clean low end stays (Tube Screamer)
        {1500,1.f,3.f, 1.5f,60.f, 3200,.2f, 0},       // DIST: treble into two diodes, dark after them (RAT)
        {2500,1.f,.9f, 3.f,100.f, 3000,.35f, 0},      // FUZZ: lopsided, and starved by loud hits
        {4000,1.f,.6f, .9f,12.f, 9000,.6f, 0},        // FOLD: sine folder
        {110,.6f,1.f, 1.f,24.f, 20000,1.f, 0},        // HARD: clean clipping, bright
    };
    static constexpr int points=9;
    // Level in dB at DRIVE 0, 16 ... 128 that keeps drum hits as loud as they came in (tools/drive_measure.cpp).
    static constexpr float level[types][points]={
#include "drive_levels.inc"
    };
    void reset(){                             // after controls(): at rest there is no sound
        pre_=post_=env_=dc_=tone_lp_=0;before_=bias_;
        for(auto& y:y_)y=bias_;
        for(auto& x:x_)x=0;
        for(auto& p:p_)p=rest_;
        for(auto& q:q_)q=rest_;
    }
    void controls(int drive,int bias,int tone,int type){
        on_=drive>0;type_=type<0?0:type>=types?types-1:type;
        const Shape& s=shapes[type_];
        const float d=float(drive)/127.f;
        gain_=s.least*fast::pow(s.most/s.least,d);
        pre_a_=pole(s.pre_hz);post_a_=pole(s.post_hz);
        bias_=float(bias-64)/64.f*.8f;rest_=mean(type_,bias_,bias_);
        const float at=float(drive)/16.f;const int i=int(at);
        const float db=level[type_][i]+(level[type_][i+1<points?i+1:i]-level[type_][i])*(at-float(i));
        out_=fast::exp2(db*(1/6.0206f));
        const int t=tone-64;tone_dark_=t<0;tone_on_=t!=0;
        tone_a_=t<0?pole(20000.f*fast::exp2(float(t)*(5.6438562f/64.f))):pole(1000);   // as TrackInsert
        tone_g_=t<0?0:float(t)/32.f;tone_norm_=1/(1+tone_g_*.5f);
    }
    void process(float* io,unsigned n){
        if(on_)switch(type_){
            case Soft:run<Soft>(io,n);break;case Scream:run<Scream>(io,n);break;case Dist:run<Dist>(io,n);break;
            case Fuzz:run<Fuzz>(io,n);break;case Fold:run<Fold>(io,n);break;default:run<Hard>(io,n);
        }
        if(tone_on_)for(unsigned i=0;i<n;++i){
            const float x=io[i];tone_lp_+=tone_a_*(x-tone_lp_);
            io[i]=tone_dark_?tone_lp_:(x+tone_g_*(x-tone_lp_))*tone_norm_;
        }
    }
    // The mean of the clipping curve between two inputs. For y/sqrt(1+y^2) that is (a+b)/(sqrt(1+a^2)+sqrt(1+b^2)).
    static float mean(int type,float a,float b){
        const auto root=[](float v){return __builtin_sqrtf(1+v*v);};
        const auto bend=[&](float p,float q){return (p+q)/(root(p)+root(q));};
        const float mid=.5f*(a+b),d=b-a,wide=__builtin_fabsf(d);
        switch(type){
        case Soft:return bend(a,b);
        case Scream:case Dist:return .7f*bend(a,b)+.3f*bend(a*.12f,b*.12f);       // diodes: a knee, then a slow rise
        case Fuzz:{
            constexpr float k=1.8f;
            if(a>=0&&b>=0)return bend(a,b);
            if(a<=0&&b<=0)return bend(k*a,k*b)*(1/k);
            if(wide<.02f)return mid;
            const auto area=[&](float v){return v>0?root(v)-1:(root(k*v)-1)*(1/(k*k));};
            return (area(b)-area(a))/d;
        }
        case Fold:{
            const float h=.5f*d,sinc=wide<.02f?1.f:fast::sin_turns(h*.15915494f)/h;
            return fast::sin_turns(mid*.15915494f)*sinc;
        }
        default:{
            const auto inside=[](float v){return __builtin_fabsf(v)<=1;};
            if(inside(a)&&inside(b))return mid;
            if(a>=1&&b>=1)return 1;
            if(a<=-1&&b<=-1)return -1;
            if(wide<.02f)return fast::clamp(mid,-1,1);
            const auto area=[&](float v){return inside(v)?.5f*v*v:__builtin_fabsf(v)-.5f;};
            return (area(b)-area(a))/d;
        }}
    }
private:
    static float pole(float hz){return 1-fast::exp(-6.2831853f*hz/44100.f);}
    template<int type> void run(float* io,unsigned n){
        constexpr Shape s=shapes[type];
        float pre=pre_,post=post_,env=env_,dc=dc_,before=before_;
        float y1=y_[0],y2=y_[1],y3=y_[2],x1=x_[0],x2=x_[1],x3=x_[2],x4=x_[3],p1=p_[0],p2=p_[1],p3=p_[2],q1=q_[0],q2=q_[1];
        const float gain=gain_,low=gain*s.pre_low,high=gain*s.pre_high,out=out_;
        const bool lopsided=type==Fuzz||bias_!=0;
        for(unsigned i=0;i<n;++i){
            const float x=io[i];
            pre+=pre_a_*(x-pre);
            float y=low*pre+high*(x-pre)+bias_;
            if(type==Fuzz){                  // a loud hit charges the input capacitor and pushes the bias away
                const float a=__builtin_fabsf(x);
                env+=(a>env?.03f:.0006f)*(a-env);y-=.35f*gain*env;
            }
            // Cubic half-way point, the clipper over both halves, then a seven-tap half-band filter back down.
            const float half=(9*(y2+y1)-y3-y)*(1/16.f);
            const float p=mean(type,before,half),q=mean(type,half,y1);
            float c=.5f*q2+(9/32.f)*(p2+p1)-(1/32.f)*(p3+p)-rest_;
            before=y1;y3=y2;y2=y1;y1=y;p3=p2;p2=p1;p1=p;q2=q1;q1=q;
            if(s.clean!=0)c+=s.clean*(.75f*x3+.25f*x4);
            x4=x3;x3=x2;x2=x1;x1=x;
            if(s.post_high!=1){post+=post_a_*(c-post);c=post+s.post_high*(c-post);}
            if(lopsided){dc+=.0017f*(c-dc);c-=dc;}   // 12 Hz
            io[i]=c*out;
        }
        pre_=pre;post_=post;env_=env;dc_=dc;before_=before;
        y_[0]=y1;y_[1]=y2;y_[2]=y3;x_[0]=x1;x_[1]=x2;x_[2]=x3;x_[3]=x4;p_[0]=p1;p_[1]=p2;p_[2]=p3;q_[0]=q1;q_[1]=q2;
    }
    bool on_=false,tone_on_=false,tone_dark_=false;int type_=0;
    float gain_=1,out_=1,bias_=0,rest_=0,pre_a_=1,post_a_=1,tone_a_=1,tone_g_=0,tone_norm_=1;
    float pre_=0,post_=0,before_=0,env_=0,dc_=0,tone_lp_=0,y_[3]={},x_[4]={},p_[3]={},q_[2]={};
};
}
