// SPDX-License-Identifier: MIT
#include "core/track_fx.h"
#include <cassert>
#include <cmath>
#include <vector>
static double energy(const std::vector<float>& v){double e=0;for(float x:v){assert(std::isfinite(x));e+=x*x;}return e;}
static std::vector<float> impulse(md::FxValues f,md::FxValues r,int note=60,int length=44100){
    md::TrackFx fx;fx.controls(f,r);fx.reset();fx.trigger(note);std::vector<float> out(length);for(int i=0;i<length;++i)out[i]=fx.process(i==0?.25f:0);return out;
}
static double tone_energy(md::FxValues f,float hz){
    md::TrackFx fx;fx.controls(f,md::resonator_defaults);fx.reset();fx.trigger(60);
    double energy=0;
    for(int i=0;i<16384;++i){float y=fx.process(.1f*std::sin(6.28318530718f*hz*i/44100));if(i>=8192)energy+=y*y;}
    return energy;
}
int main(){
    // Reset must discard ringing while preserving valid knob caches.
    for(int model=0;model<=4;++model){
        md::TrackFx used;
        auto res=md::resonator_defaults;
        res[0]=model;res[3]=90;res[7]=64;
        md::FxValues preset={{12,92,32,0,0,50,86,24}};
        used.controls(preset,res);used.reset();used.trigger(60);
        for(int i=0;i<512;++i)used.process(.1f);
        used.reset();used.trigger(60);
        auto expected=impulse(preset,res,60,2048);
        for(int i=0;i<2048;++i)assert(std::abs(used.process(i==0?.25f:0)-expected[i])<1e-6f);
    }
    // Cached DaisySP bank is numerically identical to the original per-sample
    // BAND_PASS implementation for fixed coefficients.
    daisysp::ResonatorSvf<4> original,cached;original.Init();cached.Init();
    float freq[4]={.001f,.01f,.03f,.1f},q[4]={2,10,100,1000},gain[4]={.25f,.2f,-.1f,.05f};cached.Configure(freq,q,gain);
    for(int i=0;i<4096;++i){float x=i==0?.25f:0,y=0;original.Process<daisysp::ResonatorSvf<4>::BAND_PASS,false>(freq,q,gain,x,&y);assert(y==cached.ProcessCached(x));}
    auto f=md::filter_defaults,r=md::resonator_defaults;
    auto plain=impulse(f,r);assert(energy(plain)>1e-8);
    // Manual-defined neutral setting must pass the input sample-for-sample.
    assert(plain[0]==.25f);for(size_t i=1;i<plain.size();++i)assert(plain[i]==0);
    // The manual's four endpoint cases: lowpass, highpass, bandpass, bypass.
    auto lp=f;lp[1]=64;assert(tone_energy(lp,80)>tone_energy(lp,8000)*100);
    auto hp=f;hp[0]=64;assert(tone_energy(hp,8000)>tone_energy(hp,80)*100);
    auto bp=f;bp[0]=64;bp[1]=0;
    float centre=20*std::pow(14700.f/20,64.f/127);
    assert(tone_energy(bp,centre)>tone_energy(bp,60)*10);
    assert(tone_energy(bp,centre)>tone_energy(bp,8000)*10);
    assert(tone_energy(bp,centre)>1e-5); // WIDTH=0 passes a band, not silence.
    // Narrowing the base/width window suppresses high-frequency energy.
    auto narrow=f;narrow[1]=8;auto low=impulse(narrow,r);assert(energy(low)<energy(plain));
    md::TrackFx env;f[4]=64;f[5]=32;f[6]=80;env.controls(f,r);env.reset();env.trigger(60);env.process(0);
    float start=env.envelope(),cut=env.high_cutoff();for(int i=0;i<4000;++i)env.process(0);assert(env.envelope()>start);assert(env.high_cutoff()>cut);
    for(int i=0;i<441000;++i)env.process(0);assert(env.envelope()==0);
    f[4]=0;f[5]=127;env.controls(f,r);env.trigger(60);for(int i=0;i<44100;++i)env.process(0);assert(env.envelope()==1);
    env.trigger(72);env.process(0);float upper=env.high_cutoff();env.trigger(60);env.process(0);assert(upper==env.high_cutoff()); // filter frequency is independent of trigger pitch
    // Envelope delay holds the initial cutoff, then allows attack to start.
    auto delayed=md::filter_defaults;delayed[3]=64;delayed[5]=127;delayed[6]=80;
    md::TrackFx waiting;waiting.controls(delayed,md::resonator_defaults);waiting.reset();waiting.trigger(60);
    for(int i=0;i<1000;++i)waiting.process(0);
    assert(waiting.envelope()==0);
    for(int i=0;i<5000;++i)waiting.process(0);
    assert(waiting.envelope()==1);
    waiting.trigger(72);waiting.process(0);assert(waiting.envelope()==0);
    // Shared ENV translates both non-clipped edges without changing log width.
    auto sweep=md::filter_defaults;sweep[0]=40;sweep[1]=30;sweep[5]=127;sweep[6]=80;
    md::TrackFx sweeping;sweeping.controls(sweep,md::resonator_defaults);sweeping.reset();
    float ratio=sweeping.low_cutoff()/sweeping.high_cutoff();sweeping.trigger(60);
    for(int i=0;i<128;++i)sweeping.process(0);
    assert(std::abs(sweeping.low_cutoff()/sweeping.high_cutoff()-ratio)<ratio*1e-5);
    // Drive changes the input even with both cutoff stages open; zero is dry.
    auto driven=md::filter_defaults;driven[7]=127;
    auto distortion=impulse(driven,md::resonator_defaults);assert(distortion!=plain);
    assert(energy(distortion)>0);
    md::TrackFx tracking;r=md::resonator_defaults;r[0]=1;r[1]=60;r[3]=127;
    tracking.controls(md::filter_defaults,r);tracking.reset();tracking.trigger(72);tracking.process(.25f);
    assert(tracking.resonator_note()==72);
    for(int model=1;model<=4;++model){
        r=md::resonator_defaults;r[0]=model;r[3]=127;
        auto sound=impulse(md::filter_defaults,r);assert(energy(sound)>1e-8);assert(sound!=plain);
        assert(impulse(md::filter_defaults,r,72)!=sound);
        for(int c=1;c<8;++c){auto changed=r;changed[c]=c==1?72:c==3?32:127;auto other=impulse(md::filter_defaults,changed);assert(other!=sound);}
        // EXCITE=0 stops new feeding but preserves exactly the existing tail.
        md::TrackFx gate,reference;
        gate.controls(md::filter_defaults,r);reference.controls(md::filter_defaults,r);
        gate.reset();reference.reset();gate.trigger(60);reference.trigger(60);
        for(int i=0;i<1024;++i){float input=i==0?.25f:0;gate.process(input);reference.process(input);}
        auto closed=r;closed[7]=0;gate.controls(md::filter_defaults,closed);
        double ring=0;
        for(int i=0;i<4096;++i){float expected=reference.process(0),actual=gate.process(.1f);
            assert(std::abs(actual-expected)<2e-6f);ring+=actual*actual;}
        assert(ring>1e-10);
        auto silent=impulse(md::filter_defaults,closed);assert(energy(silent)==0);
        closed[3]=0;md::TrackFx dry;dry.controls(md::filter_defaults,closed);dry.reset();dry.trigger(60);
        for(int i=0;i<128;++i)assert(dry.process(.125f)==.125f);
        // Rings decay, remain finite at both control extremes, and reset cleanly.
        r[2]=0;auto tail=impulse(md::filter_defaults,r,60,44100);double last=0;for(int i=33075;i<44100;++i)last+=tail[i]*tail[i];assert(last<1e-7);
        for(int edge:{0,127}){auto rr=r;for(int c=2;c<8;++c)rr[c]=edge;rr[0]=model;rr[1]=edge?96:24;auto ff=md::filter_defaults;for(int& x:ff)x=edge;auto extreme=impulse(ff,rr,edge?127:0,8192);assert(energy(extreme)<8192*64.);}
    }
    // Model changes under excitation and full key tracking never produce NaNs.
    md::TrackFx fx;r=md::resonator_defaults;r[3]=127;r[7]=0;
    for(int model=0;model<5;++model){r[0]=model;fx.controls(md::filter_defaults,r);fx.trigger(24+model*20);for(int i=0;i<2048;++i)assert(std::isfinite(fx.process(i<200?.2f:0)));}
    fx.reset();for(int i=0;i<4096;++i)assert(fx.process(0)==0);
    // Block process() equals per-sample process() for any block size, with
    // control changes and triggers between blocks (tolerance only for compilers
    // that fuse multiply-adds differently in the two paths).
    unsigned seed=7;auto rnd=[&seed]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
    for(int run=0;run<60;++run){
        md::TrackFx a,b;md::FxValues f=md::filter_defaults,re=md::resonator_defaults;
        a.controls(f,re);b.controls(f,re);a.reset();b.reset();
        for(int block=0;block<200;++block){
            unsigned n=1+rnd()%64;float buf[64];
            if(rnd()%4==0){f[rnd()%8]=int(rnd()%128);if(rnd()%3==0){re[0]=int(rnd()%5);re[rnd()%8]=int(rnd()%128);re[3]|=32;}a.controls(f,re);b.controls(f,re);}
            if(rnd()%6==0){int note=30+int(rnd()%60);a.trigger(note);b.trigger(note);}
            for(unsigned i=0;i<n;++i)buf[i]=rnd()%3?float(rnd()>>8)/16777216.f-.25f:0;
            float expected[64];for(unsigned i=0;i<n;++i)expected[i]=a.process(buf[i]);
            b.process(buf,n);
            for(unsigned i=0;i<n;++i)assert(std::abs(buf[i]-expected[i])<1e-4f);
        }
    }
}
