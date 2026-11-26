// SPDX-License-Identifier: MIT
#include "core/mix_fx.h"
#include "core/engine.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace md;
struct ProbeMachine final:Machine {
    Controls effective{};
    bool accepts(const Trigger&)const override{return true;}
    void set_base(const Controls& c)override{effective=c;}
    void note_on(const Hit& h,const Controls& base)override{effective=base;for(int c=0;c<8;++c)if(h.lock_mask&(1<<c))effective[c]=h.locks[c];}
    void note_off()override{}
    void reset()override{}
    void render(float* out,uint32_t n)override{while(n--)*out++=effective[0];}
};
static float energy(Lfo& l,int n){float e=0;while(n--){float v=l.process();assert(std::isfinite(v));e+=v*v;}return e;}
int main(){
    ProbeMachine probe;Engine engine(probe);Controls base{};base.fill(64);engine.enqueue_base(0,base);
    Hit hit;hit.lock_mask=1;hit.locks[0]=100;engine.enqueue_hit(0,hit);
    std::array<int,8> offsets{};offsets[0]=5;engine.modulation(offsets);float sample=0;engine.render(&sample,1);assert(sample==105);
    engine.modulation({});engine.render(&sample,1);assert(sample==100); // restore the hit lock, not base 64
    hit.trigger.probability=0;hit.locks[0]=20;engine.enqueue_hit(2,hit);engine.render(&sample,1);assert(sample==100);
    TrackInsert insert;insert.controls(track_fx_defaults);
    for(float x:{-.7f,0.f,.3f,2.f})assert(insert.process(x)==x);
    auto f=track_fx_defaults;f[0]=127;insert.controls(f);insert.reset();assert(insert.process(.3f)==.3f);assert(insert.process(.8f)==.3f);
    f[0]=0;f[1]=100;f[2]=0;insert.controls(f);float soft=insert.process(.5f);f[2]=127;insert.controls(f);float hard=insert.process(.5f);assert(std::abs(soft-hard)>.01f);
    for(int curve=0;curve<128;++curve){f[2]=curve;insert.controls(f);for(float x:{-8.f,0.f,8.f})assert(std::isfinite(insert.process(x)));}
    float types[3];for(int type=0;type<3;++type){f[6]=type;f[2]=64;insert.controls(f);types[type]=insert.process(.5f);for(int curve:{0,64,127}){f[2]=curve;insert.controls(f);for(float x:{-8.f,0.f,8.f})assert(std::isfinite(insert.process(x)));}}
    assert(types[0]!=types[1]&&types[1]!=types[2]);
    f[1]=0;for(int type=0;type<3;++type){f[6]=type;insert.controls(f);assert(insert.distort(.123f)==.123f);}
    Lfo a,b;auto l=lfo_defaults;l[0]=96;l[1]=8;l[7]=127;l[4]=1;
    a.reset();b.reset();a.controls(l,120);b.controls(l,60);a.trigger();b.trigger();
    // BPM-linked speed doubles at double BPM.
    float av=0,bv=0;for(int i=0;i<100;++i)av=a.process();for(int i=0;i<199;++i)bv=b.process();assert(std::abs(av-bv)<.01f);
    l[1]=20;a.reset();b.reset();a.controls(l,120);b.controls(l,60);a.trigger();b.trigger();for(int i=0;i<1000;++i)assert(a.process()==b.process());
    // Opposite directions produce opposite sine phases.
    l[0]=96;a.reset();a.controls(l,120);l[0]=32;b.reset();b.controls(l,120);a.trigger();b.trigger();for(int i=0;i<1000;++i)assert(std::abs(a.process()+b.process())<.001f);
    for(int mode=0;mode<5;++mode)for(int wave=0;wave<7;++wave){l[0]=96;l[4]=wave;l[6]=mode;a.reset(9);a.controls(l,120);a.trigger();assert(energy(a,5000)>=0);}
    l[0]=127;l[1]=11;l[4]=1;l[6]=2;a.reset();a.controls(l,120);for(int i=0;i<20;++i)a.process();a.trigger();av=a.process();for(int i=0;i<100;++i)assert(a.process()==av);
    l[6]=3;a.reset();a.controls(l,120);a.trigger();energy(a,10000);av=a.process();for(int i=0;i<100;++i)assert(a.process()==av);
    l[6]=4;a.reset();a.controls(l,120);a.trigger();energy(a,10000);av=a.process();for(int i=0;i<100;++i)assert(a.process()==av);
    l[6]=1;l[7]=64;a.reset();a.controls(l,120);a.trigger();assert(energy(a,1000)==0);
    SendBus bus;bus.tempo(300);float dl,dr,rl,rr;float de=0,re=0;
    for(int i=0;i<44100;++i){float impulse=i==0?1.f:0;bus.process(impulse,impulse,impulse,impulse,dl,dr,rl,rr);de+=dl*dl+dr*dr;re+=rl*rl+rr*rr;}
    assert(de>1&&re>0);bus.reset();bus.process(0,0,0,0,dl,dr,rl,rr);assert(dl==0&&dr==0&&rl==0&&rr==0);
    // Tempo-relative TIME and feedback zero produce one repeat at the exact tap.
    auto delay=delay_defaults,reverb=reverb_defaults;delay[0]=1;delay[3]=0;bus.controls(delay,reverb,120);bus.reset();
    int first_delay=-1,delay_count=0;for(int i=0;i<3000;++i){bus.process(i==0?1:0,0,0,0,dl,dr,rl,rr);if(std::abs(dl)+std::abs(dr)>1e-8f){if(first_delay<0)first_delay=i;++delay_count;}}
    assert(first_delay==689&&delay_count==1);
    // Predelay blocks all new reverb energy until its delay plus first FDN tap.
    reverb[0]=127;bus.controls(delay,reverb,120);bus.reset();float early=0,late=0;
    for(int i=0;i<20000;++i){bus.process(0,0,i==0?1:0,0,dl,dr,rl,rr);if(i<11025)early+=std::abs(rl)+std::abs(rr);else late+=std::abs(rl)+std::abs(rr);}
    assert(early==0&&late>0);
    // Longer DEC sustains a greater late tail with identical damping.
    auto tail=[&](int decay){reverb[0]=0;reverb[1]=decay;bus.controls(delay,reverb,120);bus.reset();double e=0;for(int i=0;i<88200;++i){bus.process(0,0,i==0?1:0,0,dl,dr,rl,rr);if(i>22050)e+=rl*rl+rr*rr;}return e;};
    assert(tail(110)>tail(20)*10);
    MasterProcessor master;auto m=master_defaults,c=compressor_defaults;master.controls(m,c);float left=.4f,right=-.3f;master.process(left,right,0,false);assert(left==.4f&&right==-.3f);
    assert(c[7]==0);c[0]=20;c[1]=0;c[4]=7;master.controls(m,c);
    for(int i=0;i<44100;++i){left=right=.5f;master.process(left,right,0,false);}assert(left==.5f);
    c[7]=127;master.controls(m,c);for(int i=0;i<44100;++i){left=right=.5f;master.process(left,right,0,false);}assert(left<.1f);
    // External sidechain is independent of the audible mix level.
    master.reset();for(int i=0;i<44100;++i){left=right=.01f;master.process(left,right,1,true);}assert(left<.005f);
    std::cout<<"PASS inserts, LFO timing/direction/waves/modes, send tails and compressor\n";
}
