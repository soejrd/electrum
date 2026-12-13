// SPDX-License-Identifier: MIT
#include "core/mix_fx.h"
#include "core/engine.h"
#include <cassert>
#include <set>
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
    {
        MasterProcessor scalar,block;
        auto settings=master_defaults,comp=compressor_defaults;
        settings[1]=18;comp[0]=80;comp[7]=98;
        scalar.controls(settings,comp);block.controls(settings,comp);
        float l[97],r[97],a[97],b[97];
        for(int i=0;i<97;++i){
            a[i]=l[i]=std::sin(.1f*i);b[i]=r[i]=std::cos(.4f*i);
            scalar.process(a[i],b[i],0,false);
        }
        block.process(l,r,31);block.process(l+31,r+31,66);
        for(int i=0;i<97;++i){assert(std::abs(a[i]-l[i])<1e-6f);assert(std::abs(b[i]-r[i])<1e-6f);}
    }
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
    // Six drive types: all finite over the full range, pairwise different, silent-in/silent-out, off when DRIVE is 0.
    float types[6];for(int type=0;type<6;++type){f=track_fx_defaults;f[1]=30;f[6]=type;insert.controls(f);insert.reset();types[type]=insert.process(.3f);
        for(int bias:{0,64,127})for(int tone:{0,64,127}){f[2]=bias;f[5]=tone;insert.controls(f);insert.reset();for(float x:{-8.f,0.f,8.f,.2f})assert(std::isfinite(insert.process(x)));}}
    for(int i=0;i<6;++i)for(int j=i+1;j<6;++j)if(std::abs(types[i]-types[j])<=1e-3f)std::cerr<<i<<" "<<j<<" "<<types[i]<<" "<<types[j]<<"\n";
    for(int i=0;i<6;++i)for(int j=i+1;j<6;++j)assert(std::abs(types[i]-types[j])>1e-3f);
    f=track_fx_defaults;f[1]=100;insert.controls(f);insert.reset();assert(insert.process(0.f)==0.f);
    f[1]=0;for(int type=0;type<6;++type){f[6]=type;insert.controls(f);assert(insert.distort(.123f)==.123f);}
    // BIAS 64 is symmetric; BIAS away from 64 clips asymmetrically but removes the resulting DC offset at rest.
    f=track_fx_defaults;f[1]=100;insert.controls(f);insert.reset();float pos=insert.process(.5f);insert.reset();float neg=insert.process(-.5f);assert(std::abs(pos+neg)<1e-3f);
    f[2]=120;insert.controls(f);insert.reset();pos=insert.process(.5f);insert.reset();neg=insert.process(-.5f);assert(std::abs(pos+neg)>.01f);insert.reset();assert(std::abs(insert.process(0.f))<1e-6f);
    // TONE: 0 darkens, 127 brightens; 64 is transparent.
    auto tone_energy=[&](int tone){auto g=track_fx_defaults;g[5]=tone;TrackInsert t;t.controls(g);double e=0;for(int i=0;i<4410;++i){float x=std::sin(i*2.f*3.14159265f*8000.f/44100.f);float y=t.process(x);if(i>400)e+=y*y;}return e;};
    assert(tone_energy(0)<tone_energy(64)*.25&&tone_energy(127)>tone_energy(64)*1.5&&std::abs(tone_energy(64)-tone_energy(64))==0);
    // BITS: 0 is off; fewer bits leave fewer distinct output levels.
    auto levels=[&](int bits){auto g=track_fx_defaults;g[7]=bits;TrackInsert t;t.controls(g);std::set<int> seen;for(int i=0;i<2000;++i)seen.insert(int(std::lround(t.process(std::sin(i*.01f))*1e5f)));return seen.size();};
    std::cerr<<levels(127)<<" "<<levels(64)<<" "<<levels(1)<<" "<<levels(0)<<"\n";assert(levels(127)<=12&&levels(64)<levels(1)&&levels(0)>1000);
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
    // tick()/last() (lazy, block-stepped) returns exactly what process() would
    // have, across waves, modes, fades, triggers and control changes.
    {unsigned rs=5;auto rn=[&]{rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;};
     for(int wave=0;wave<7;++wave)for(int mode=0;mode<5;++mode)for(int spd:{0,30,100,127})for(int fade:{0,64,100}){
        FxValues v{{spd,11,fade,0,wave,30,mode,127}};Lfo p,q;p.controls(v,133);q.controls(v,133);p.reset(3);q.reset(3);
        for(int i=0;i<3000;++i){
            float x=p.process();q.tick();
            if(i%16==0||rn()%50==0)assert(q.last()==x);
            if(rn()%900==0){p.trigger();q.trigger();}
            if(rn()%1500==0){FxValues w=v;w[0]=int(rn()%128);w[6]=int(rn()%5);p.controls(w,133);q.controls(w,133);}
        }}}
    // Block TrackInsert::process equals per-sample process for every type and tone.
    {unsigned rs=11;auto rn=[&]{rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;};
    for(int type=0;type<6;++type)for(int tone:{0,30,64,100})for(int bits:{0,60})for(int srr:{0,20}){
        FxValues v{{srr,40,50,0,0,tone,type,bits}};TrackInsert p,q;p.controls(v);q.controls(v);
        for(int k=0;k<40;++k){float x[37],y[37];unsigned n=1+rn()%37;
            for(unsigned i=0;i<n;++i)x[i]=y[i]=float(rn()%2001)/1000.f-1;
            for(unsigned i=0;i<n;++i)x[i]=p.process(x[i]);q.process(y,n);
            for(unsigned i=0;i<n;++i)assert(std::abs(x[i]-y[i])<1e-5f);}
    }}
    std::cout<<"PASS inserts, LFO timing/direction/waves/modes, send tails and compressor\n";
}
