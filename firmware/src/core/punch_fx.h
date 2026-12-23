// SPDX-License-Identifier: MIT
#pragma once
// Punch-in effects: each works for as long as its key is held, and letting go returns to the beat where it would have been.
// The ones here work on the whole mix. The notes and decays (OCT-, DEC, STUTTER, ARP) are the player's.
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace md {
class PunchFx {
public:
    enum Key { Repeat8,Repeat16,Repeat32,Repeat16T,Reverse,TapeStop,LowPass,HighPass,OctDown,OctUp,DecShort,DecLong,Stutter8,Stutter16,Arp,Crush,key_count };
    static constexpr unsigned bit(int key){return 1u<<key;}
    static constexpr unsigned time_keys=(1u<<(TapeStop+1))-1;      // Repeat8 to TapeStop: only one of these at a time
    static constexpr std::uint32_t ring=1u<<19,shift=1u<<12,floats=2*(ring+shift);   // eleven seconds of the mix, for the slowest tempo
    void attach(float* memory){
        std::fill_n(memory,floats,0.f);
        past_[0]=memory;past_[1]=memory+ring;late_[0]=past_[1]+ring;late_[1]=late_[0]+shift;
    }
    // `line`: the time of any grid line, `sixteenth`: samples; `now`: the time of the first sample, all on one clock.
    void process(float* left,float* right,unsigned n,unsigned keys,double line,double sixteenth,double now){
        const std::uint64_t first=written_;
        // A loop that is held very long keeps its sound: nothing new is written over it.
        const bool write=!(head_.mode==Loop&&head_.at>std::int64_t(ring)/2);
        if(write){for(unsigned i=0;i<n;++i){const std::uint32_t w=std::uint32_t(written_+i)&(ring-1);past_[0][w]=left[i];past_[1][w]=right[i];}written_+=n;}
        const unsigned pressed=keys&~keys_;keys_=keys;
        for(int k=0;k<key_count;++k)if(pressed>>k&1)order_[k]=++presses_;
        int latest=-1;
        for(int k=0;k<key_count;++k)if(keys&time_keys&bit(k)&&(latest<0||order_[k]>order_[latest]))latest=k;   // the last one pressed counts
        if(latest!=key_){key_=latest;turn(latest,line,sixteenth,now,first);}
        if(head_.mode!=Live||fade_)for(unsigned i=0;i<n;++i){
            const float in[2]={left[i],right[i]};float y[2];
            head_.read(*this,in,y);
            if(fade_){
                float x[2];old_.read(*this,in,x);const float a=float(fade_--)/fade_length;
                for(int c=0;c<2;++c)y[c]+=(x[c]-y[c])*a;
            }
            left[i]=y[0];right[i]=y[1];
        }
        octave(left,right,n,keys>>OctUp&1);
        crush(left,right,n,keys>>Crush&1);
        filter(left,right,n,keys);
    }
private:
    enum Mode { Live,Loop,Backward,Stopping };
    static constexpr int fade_length=128;
    struct Head {
        Mode mode=Live;
        std::int64_t at=0,start=0;     // samples since the start, and where that is in the past
        std::int64_t length=1;
        double place=0;
        void read(const PunchFx& f,const float (&in)[2],float (&y)[2]){
            y[0]=in[0];y[1]=in[1];
            if(mode==Live)return;
            const std::int64_t t=at++;
            if(mode==Loop){
                if(t<0)return;
                const std::int64_t p=t%length;const bool first=t<length;
                const float g=std::min(first?1.f:float(p+1)/16,std::min(1.f,float(length-p)/64));
                for(int c=0;c<2;++c)y[c]=(first?in[c]:f.past(c,start+p))*g;
            }else if(mode==Backward){
                if(t>=length){start+=2*length;at=1;read_back(f,0,y);return;}
                read_back(f,t,y);
            }else{
                const double rate=1-double(t)/double(length);
                if(rate<=0){y[0]=y[1]=0;return;}
                const std::int64_t i=std::int64_t(place);const float a=float(place-double(i)),g=std::min(1.f,float(rate)*12);
                for(int c=0;c<2;++c){const float u=f.past(c,start+i),v=f.past(c,start+i+1);y[c]=(u+(v-u)*a)*g;}
                place+=rate;
            }
        }
        void read_back(const PunchFx& f,std::int64_t t,float (&y)[2]) const {
            const float g=std::min(1.f,std::min(float(t+1)/64,float(length-t)/64));
            for(int c=0;c<2;++c)y[c]=f.past(c,start-1-t)*g;
        }
    };
    float past(int c,std::int64_t i) const {return i<0?0.f:past_[c][std::uint32_t(i)&(ring-1)];}
    void turn(int key,double line,double sixteenth,double now,std::uint64_t first){
        old_=head_;fade_=fade_length;
        Head h;
        if(key>=Repeat8&&key<=Repeat16T){
            constexpr float sixteenths[4]={2,1,.5f,2/3.f};
            const double length=sixteenth*sixteenths[key];
            h.mode=Loop;h.length=std::max<std::int64_t>(std::llround(length),64);
            if(head_.mode==Loop){h.at=head_.at;h.start=head_.start;}      // the same sound, in shorter or longer pieces
            else{
                // From the last grid line, so that a late press still loops the hit on it; a press just before a line waits for it.
                double from=line+std::floor((now-line)/length)*length;
                if(now-from>.75*length)from+=length;
                h.at=std::llround(now-from);
                if(h.at>std::int64_t(first))h.at=0;
                h.start=std::int64_t(first)-h.at;
            }
        }else if(key==Reverse){h.mode=Backward;h.start=std::int64_t(first);h.length=std::int64_t(std::min(16*sixteenth,double(ring/2-1024)));}
        else if(key==TapeStop){h.mode=Stopping;h.start=std::int64_t(first);h.length=std::max<std::int64_t>(std::llround(4*sixteenth),64);}
        head_=h;
    }
    // Two overlapping grains read twice as fast as the sound comes in.
    void octave(float* left,float* right,unsigned n,bool on){
        constexpr int grain=1536;
        for(unsigned i=0;i<n;++i){
            late_[0][write_]=left[i];late_[1][write_]=right[i];
            if(on||up_>0){
                up_=std::clamp(up_+(on?1.f:-1.f)/fade_length,0.f,1.f);
                const int a=grain-phase_,b=grain-(phase_+grain/2)%grain;
                const float ga=1-std::fabs(2*float(phase_)/grain-1),gb=1-ga;
                float* const io[2]={left+i,right+i};
                for(int c=0;c<2;++c){const float y=late_[c][(write_-unsigned(a))&(shift-1)]*ga+late_[c][(write_-unsigned(b))&(shift-1)]*gb;*io[c]+=(y-*io[c])*up_;}
                phase_=(phase_+1)%grain;
            }
            write_=(write_+1)&(shift-1);
        }
    }
    void crush(float* left,float* right,unsigned n,bool on){
        if(!on&&crushed_<=0)return;
        for(unsigned i=0;i<n;++i){
            crushed_=std::clamp(crushed_+(on?1.f:-1.f)/fade_length,0.f,1.f);
            if(++held_>=8){held_=0;hold_[0]=std::floor(left[i]*16+.5f)/16;hold_[1]=std::floor(right[i]*16+.5f)/16;}
            left[i]+=(hold_[0]-left[i])*crushed_;right[i]+=(hold_[1]-right[i])*crushed_;
        }
    }
    // Both glide in and out. 0 is open.
    struct Sweep { float place=0,low[2]{},band[2]{}; };
    void filter(float* left,float* right,unsigned n,unsigned keys){
        sweep(low_,left,right,n,keys>>LowPass&1,false);sweep(high_,left,right,n,keys>>HighPass&1,true);
    }
    static void sweep(Sweep& s,float* left,float* right,unsigned n,bool on,bool high){
        if(!on&&s.place<.004f){s=Sweep{};return;}
        for(unsigned at=0;at<n;at+=16){
            s.place+=((on?1.f:0.f)-s.place)*.0045f*2;           // about 40 ms
            const float hz=high?20*std::exp2(6*s.place):18000*std::exp2(-5.5f*s.place);
            const float g=std::tan(3.14159265f*hz/44100),k=.7f,a1=1/(1+g*(g+k)),a2=g*a1,a3=g*a2,wet=std::min(1.f,s.place*20);
            float* const io[2]={left,right};
            for(unsigned i=at;i<std::min(n,at+16);++i)for(int c=0;c<2;++c){
                const float x=io[c][i],v3=x-s.low[c],v1=a1*s.band[c]+a2*v3,v2=s.low[c]+a2*s.band[c]+a3*v3;
                s.band[c]=2*v1-s.band[c];s.low[c]=2*v2-s.low[c];
                io[c][i]=x+((high?x-k*v1-v2:v2)-x)*wet;
            }
        }
    }
    float *past_[2]{},*late_[2]{};
    std::uint64_t written_=0;
    unsigned keys_=0,presses_=0,order_[key_count]{},write_=0;
    int key_=-1,fade_=0,phase_=0,held_=8;
    Head head_,old_;
    float up_=0,crushed_=0,hold_[2]{};
    Sweep low_,high_;
};
}
