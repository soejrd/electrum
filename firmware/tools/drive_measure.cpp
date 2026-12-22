// SPDX-License-Identifier: MIT
// Measures the candidate drive types (core/drive.h) against the ones the instrument has (TrackInsert) and against the
// diode circuit of a RAT, solved at 16 times the sample rate.
//   drive_measure levels         the table core/drive_levels.inc (build with it, then run again: it corrects itself)
//   drive_measure clips <folder> a loop of every machine for the listening page, 16-bit mono, as it enters the drive;
//                                fade-<n>.wav, the AMP envelope that follows the drive; voices.json, their levels
//   drive_measure                everything else
#include "../seed/instrument/voice_pool.h"
#include "core/drive.h"
#include "core/mix_fx.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
using Clip=std::vector<float>;
constexpr double pi=3.14159265358979323846,fs=44100;
constexpr const char* type_names[]={"OVER","RAT","FUZZ","FOLD"};
constexpr int old_type[]={0,2,3,4};
constexpr unsigned step=5168,length=32*step;   // two bars of sixteenths at 128 bpm
struct Part { const char* name;const char* machine;unsigned hits[2];int control,value; };
constexpr Part parts[]={
    {"kick","808_BD",{0x1111,0x5111},-1,0},{"snare","TRX_SD",{0x1010,0x9010},-1,0},{"hats","TRX_CH",{0x5555,0xD555},-1,0},
    {"clap","EFM_CP",{0x1010,0x1010},-1,0},{"tom","TRX_XT",{0x0448,0x2448},-1,0},{"bass","SWAV_SAW",{0x2449,0x1249},-1,0}};
static float raw_peak=0;   // of the last loop, before play() brings it to 0.7
static Clip play(const Part& part,Clip* fade=nullptr){       // with fade: the envelope goes there and not into the sound
    auto slow=std::make_unique<SoundGrid::Slow>();auto grid=std::make_unique<SoundGrid>(*slow);
    auto p=std::make_unique<md::InstrumentSnapshot>();std::memset(static_cast<void*>(p.get()),0,sizeof *p);
    int id=-1;for(int m=0;m<md::machine_count;++m)if(!std::strcmp(md::machine_names[m],part.machine))id=m;
    if(id<0){std::fprintf(stderr,"no machine %s\n",part.machine);std::exit(1);}
    for(auto& t:p->tracks){t.machine=0;for(auto& s:t.steps)std::fill_n(s.source_locks,8,-1);}
    auto& k=p->tracks[0];k.machine=id;std::copy_n(md::machine_defaults[id],8,k.source_base);
    grid->load(0,*p);
    auto& m=*grid->sounds[0].voice[0].load()->machine;md::Controls base;for(int c=0;c<8;++c)base[c]=std::uint8_t(k.source_base[c]);
    md::Amp amp;amp.controls(md::amp_defaults,128);
    Clip out(2*length);if(fade)fade->assign(2*length,1);
    for(unsigned s=0;s<64;++s){       // twice, so that the second time carries the tails of the first
        if(part.hits[s/16%2]>>(s%16)&1){md::Hit h;h.trigger.velocity=s%4?90:110;h.trigger.gate_samples=step;h.lock_mask=255;h.locks=base;m.note_on(h,base);amp.trigger(step);}
        for(unsigned at=0;at<step;at+=16){float x[16]{};m.render(x,16);amp.process(fade?&(*fade)[s*step+at]:x,16);std::copy_n(x,16,out.begin()+s*step+at);}
        if(part.hits[s/16%2]>>(s%16)&1)m.note_off();
    }
    out.erase(out.begin(),out.begin()+length);
    if(fade)fade->erase(fade->begin(),fade->begin()+length);
    float peak=0;for(float x:out)peak=std::max(peak,std::fabs(x));
    raw_peak=peak;if(peak>1e-4f)for(float& x:out)x*=.7f/peak;
    return out;
}
// Loudness as ITU-R BS.1770 weighs it, ungated.
static double loud(const Clip& x){
    double a=0,b=0,c=0,d=0,sum=0;
    for(float v:x){
        const double s=v,y=1.5308412300503478*s+a;a=-2.6509799951547297*s+1.6636551132560204*y+b;b=1.1690790799215869*s-.7125954280732254*y;
        const double z=y+c;c=-2*y+1.9891696736297957*z+d;d=y-.9891990357870394*z;sum+=z*z;
    }
    return 10*std::log10(sum/double(x.size())+1e-20);
}
static Clip fresh(Clip x,int type,int drive,int bias=64){md::Drive d;d.controls(drive,bias,64,type);d.reset();for(std::size_t i=0;i<x.size();i+=64)d.process(&x[i],unsigned(std::min<std::size_t>(64,x.size()-i)));return x;}
static Clip present(Clip x,int type,int drive,int bias=64){md::TrackInsert d;d.controls({{0,drive,bias,0,0,64,old_type[type],0}});for(std::size_t i=0;i<x.size();i+=64)d.process(&x[i],unsigned(std::min<std::size_t>(64,x.size()-i)));return x;}
// Everything that is not a harmonic of the sine, against all of it.
template<class F> static double alias(F&& drive){
    constexpr int n=8820;   // 5 Hz bins; 3155 Hz does not divide the sample rate, so aliases miss its harmonics
    Clip x(3*n);for(int i=0;i<3*n;++i)x[std::size_t(i)]=.5f*float(std::sin(2*pi*3155*i/fs));
    x=drive(x);double all=0,own=0;
    for(int i=2*n;i<3*n;++i)all+=double(x[std::size_t(i)])*x[std::size_t(i)];
    all/=n;
    for(int h=0;h*3155<fs/2;++h){double re=0,im=0;for(int i=0;i<n;++i){const double w=2*pi*3155*h*i/fs;re+=x[std::size_t(2*n+i)]*std::cos(w);im+=x[std::size_t(2*n+i)]*std::sin(w);}own+=(h?2:1)*(re*re+im*im)/n/n;}
    return 10*std::log10(std::max(all-own,1e-20)/all);
}
// The clipping stage alone, 1 = half a volt. Implicit steps, Newton for the diodes.
static Clip circuit(const Clip& x,float gain){
    constexpr int over=16;const double h=1/(fs*over),is=2.52e-9,vt=.0454,volt=.5;
    double v=0,held=0,before=0;Clip out(x.size());
    double down=0;
    for(std::size_t i=0;i<x.size();++i){
        for(int k=1;k<=over;++k){
            const double in=volt*(before+(x[i]-before)*k/over);
            double drive,g,c;
            {held+=(in-held)*(1-std::exp(-2*pi*1500*h));   // the amplifier's two gains, its rails, then 1k into the diodes
                const double y=std::clamp(gain*(held+3*(in-held)),-4.5,4.5);drive=y/1000;g=1/1000.;c=0;}
            const double old=v;
            for(int n=0;n<60;++n){const double e=std::exp(std::clamp(v/vt,-40.,40.)),f=g*v+c/h*(v-old)+is*(e-1/e)-drive,s=g+c/h+is/vt*(e+1/e),move=std::clamp(f/s,-.05,.05);v-=move;if(std::fabs(move)<1e-9)break;}
            down+=(v-down)*(1-std::exp(-2*pi*18000*h));
        }
        before=x[i];out[i]=float(down);
    }
    return out;
}
static Clip stage(const Clip& x,int type,float gain){       // the same stage in core/drive.h
    const auto& s=md::Drive::shapes[type];float pre=0,before=0;const float a=float(1-std::exp(-2*pi*s.pre_hz/fs));Clip out;
    for(float v:x){pre+=a*(v-pre);const float y=gain*(s.pre_low*pre+s.pre_high*(v-pre));out.push_back(md::Drive::mean(type,before,y));before=y;}
    return out;
}
static double bands(const Clip& a,const Clip& b,double gain){      // mean difference per octave band, dB
    double sum=0;int n=0;
    for(double f=62.5;f<12000;f*=2){
        double e[2]={};
        for(int s=0;s<2;++s){const Clip& x=s?b:a;const double w=2*pi*f/fs,al=std::sin(w)/2.8,a0=1+al;double x1=0,x2=0,y1=0,y2=0;for(float v:x){const double y=(al*(v-x2)+2*std::cos(w)*y1-(1-al)*y2)/a0;x2=x1;x1=v;y2=y1;y1=y;e[s]+=y*y;}}
        if(e[0]<1e-6)continue;
        sum+=std::fabs(10*std::log10(e[0]/(e[1]*gain*gain)));++n;
    }
    return sum/n;
}
static void save(const std::string& path,const Clip& x){
    FILE* f=std::fopen(path.c_str(),"wb");if(!f){std::perror(path.c_str());std::exit(1);}
    const auto u32=[&](std::uint32_t v){std::fwrite(&v,4,1,f);};const auto u16=[&](std::uint16_t v){std::fwrite(&v,2,1,f);};
    const auto bytes=std::uint32_t(x.size()*2);
    std::fwrite("RIFF",1,4,f);u32(36+bytes);std::fwrite("WAVEfmt ",1,8,f);u32(16);u16(1);u16(1);u32(44100);u32(88200);u16(2);u16(16);std::fwrite("data",1,4,f);u32(bytes);
    for(float v:x)u16(std::uint16_t(std::int16_t(std::lround(std::clamp(v,-1.f,1.f)*32767))));
    std::fclose(f);
}
static Part part_of(int m){
    const std::string name=md::machine_names[m],end=name.substr(name.find_first_of("_+")+1);
    const auto is=[&](std::initializer_list<const char*> l){for(const char* e:l)if(end==e)return true;return false;};
    Part p{"",md::machine_names[m],{0x0448,0x2448},-1,0};                                            // toms, bells, cymbals
    if(is({"BD","KICK","B2"}))p.hits[0]=0x1111,p.hits[1]=0x5111;
    else if(is({"SD","CP","RS","CL","NOIS"}))p.hits[0]=0x1010,p.hits[1]=0x9010;
    else if(is({"CH","HH","MA"}))p.hits[0]=0x5555,p.hits[1]=0xD555;
    else if(name.find("SWAV")==0||name.find("FM+")==0||is({"6581","SIN","WAV","6"}))p.hits[0]=0x2449,p.hits[1]=0x1249;
    return p;
}
static Clip faded(Clip x,const Clip& fade){for(std::size_t i=0;i<x.size();++i)x[i]*=fade[i];return x;}
static void clips_of_all(const std::string& folder){
    FILE* list=std::fopen((folder+"/voices.json").c_str(),"w");if(!list){std::perror("voices.json");std::exit(1);}
    const char* comma="[";std::vector<unsigned> patterns;
    for(int m=0;m<md::machine_count;++m){
        const std::string name=md::machine_names[m];const Part p=part_of(m);
        Clip fade;const Clip x=play(p,&fade);std::printf("%-10s peak %.3f%s\n",name.c_str(),double(raw_peak),raw_peak>1e-4f?"":"  silent, left out");
        if(raw_peak<=1e-4f)continue;
        std::string file=name;for(char& c:file)if(c=='+')c='-';
        save(folder+"/"+file+".wav",x);
        std::size_t n=0;while(n<patterns.size()&&patterns[n]!=p.hits[0])++n;
        if(n==patterns.size()){patterns.push_back(p.hits[0]);save(folder+"/fade-"+std::to_string(n)+".wav",fade);}
        std::fprintf(list,"%s{\"name\":\"%s\",\"level\":%.4f,\"fade\":%d}",comma,name.c_str(),double(raw_peak/.7f),int(n));comma=",\n";
    }
    std::fputs("]\n",list);std::fclose(list);
}
int main(int argc,char** argv){
    const std::string mode=argc>1?argv[1]:"";
    if(mode=="clips"&&argc>2){clips_of_all(argv[2]);return 0;}
    if(mode=="levels"){
        std::vector<Clip> all,fades;std::vector<double> dry;
        for(int m=0;m<md::machine_count;++m){Clip fade,x=play(part_of(m),&fade);for(float& v:x)v*=raw_peak/.7f;fades.push_back(fade);dry.push_back(loud(faded(x,fade)));all.push_back(std::move(x));}
        for(int t=0;t<md::Drive::types;++t){
            std::printf("{");
            for(int p=0;p<md::Drive::points;++p){const int d=std::clamp(p*16,1,127);double off=0;for(std::size_t i=0;i<all.size();++i)off+=dry[i]-loud(faded(fresh(all[i],t,d),fades[i]));std::printf("%s%.2ff",p?",":"",double(md::Drive::level[t][p])+4*d/127.+off/double(all.size()));}
            std::printf("},\n");
        }
        return 0;
    }
    std::vector<Clip> clips;for(const auto& p:parts)clips.push_back(play(p));
    std::puts("loudness against the dry sound, dB (now | new), DRIVE 20 64 127");
    for(int t=0;t<md::Drive::types;++t)for(std::size_t i=0;i<clips.size();++i){
        std::printf("%s %-6s",type_names[t],parts[i].name);const double dry=loud(clips[i]);
        for(int d:{20,64,127})std::printf("  %6.1f | %5.1f",loud(present(clips[i],t,d))-dry,loud(fresh(clips[i],t,d))-dry);
        float peak=0;for(float v:fresh(clips[i],t,127,100)){if(!std::isfinite(v)){std::puts("NOT FINITE");return 1;}peak=std::max(peak,std::fabs(v));}
        std::printf("   peak with bias %.2f\n",peak);
    }
    std::puts("aliasing of a 3155 Hz sine, dB (now | new), DRIVE 20 64 96 127");
    for(int t=0;t<md::Drive::types;++t){std::printf("%s",type_names[t]);for(int d:{20,64,96,127})std::printf("  %6.1f | %6.1f",alias([&](Clip x){return present(x,t,d);}),alias([&](Clip x){return fresh(x,t,d);}));std::puts("");}
    std::puts("against the circuit, clipping stage only: rms error after matching the level, dB, and mean octave-band difference, dB");
    const int t=md::Drive::Rat;
    for(float gain:{6.f,20.f,60.f})for(std::size_t i:{0u,1u,2u,5u}){
        const Clip a=circuit(clips[i],gain);double best=1e9,at=0,g=0;Clip mine;
        for(float scale=.05f;scale<8;scale*=1.12f){const Clip b=stage(clips[i],t,gain*scale);double ab=0,bb=0,aa=0;for(std::size_t n=1;n<a.size();++n){ab+=double(a[n])*b[n];bb+=double(b[n])*b[n];aa+=double(a[n])*a[n];}const double e=10*std::log10(std::max(1e-9,1-ab*ab/(aa*bb)));if(e<best){best=e;at=scale;g=ab/bb;mine=b;}}
        std::printf("%s gain %2.0f %-6s %6.1f  %4.1f  (input x%.2f)\n",type_names[t],double(gain),parts[i].name,best,bands(a,mine,g),at);
    }
    std::puts("time on this computer, ns per sample (now | new); only the ratio means something");
    for(int t=0;t<md::Drive::types;++t){
        double ns[2]={1e9,1e9};
        for(int turn=0;turn<6;++turn)for(int s=0;s<2;++s){
            const auto start=std::chrono::steady_clock::now();float keep=0;
            for(int r=0;r<4;++r)for(const auto& c:clips){const Clip y=s?fresh(c,t,90):present(c,t,90);keep+=y[100];}
            const double e=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/(4.*double(clips.size())*length);
            if(keep==12345)std::puts("");
            ns[s]=std::min(ns[s],e);
        }
        std::printf("%s  %5.2f | %5.2f\n",type_names[t],ns[0],ns[1]);
    }
}
