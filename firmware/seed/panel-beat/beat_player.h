#pragma once
// Plays the shared beats (firmware/g0/common/beats.h) on TRX, EFM and PI voices.
// No hardware access: the same class runs in the desktop test.
#include "../audio-test/audio_test.h" // BenchSends: shared delay and reverb
#include "../../g0/common/beats.h"
#include <atomic>

class BeatPlayer {
public:
    static constexpr unsigned tracks=BEAT_TRACKS,block=64;
    static constexpr std::size_t voice_bytes=12288;
    inline static constexpr const char* suffixes[tracks]={"TRX_BD","TRX_SD","TRX_CP","TRX_CH","TRX_OH","TRX_CB","TRX_CL","TRX_MA","TRX_RS","TRX_CY","TRX_XT",
        "EFM_BD","EFM_SD","EFM_HH","EFM_XT","PI_BD","PI_SD","PI_MA","PI_MT"};
    // Request from another thread, applied at the next block. beat 0 = stop, 1..19.
    struct Request { std::uint8_t beat=0,volume=5,bpm=128; };
    void request(Request r){ wanted_.store(std::uint32_t(r.beat)|std::uint32_t(r.volume)<<8|std::uint32_t(r.bpm)<<16,std::memory_order_relaxed); }
    // Counts played steps; the low four bits are the step now sounding.
    std::uint32_t steps_played() const { return played_.load(std::memory_order_relaxed); }
    unsigned hits() const { return hits_; }

    bool init(float* delay_memory,float* reverb_memory){
        sends_.attach(delay_memory,reverb_memory);
        sends_.controls(md::delay_defaults,md::reverb_defaults,int(bpm_));
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            if(!k.voice.ready()||md::EfmBd::required_bytes(suffixes[t])>voice_bytes)return false;
            k.amp.controls(md::amp_defaults,int(bpm_));
            if(!k.engine.enqueue_base(0,sources[t]))return false;
        }
        return true;
    }
    void render(float* left,float* right,unsigned frames){
        apply();
        int trig_at[tracks];std::fill_n(trig_at,tracks,-1);
        const double length=44100.*60/bpm_/4;
        while(beat_){
            const unsigned step=step_&15;
            const double at=next_+(step&1?length*beats[beat_-1].swing*.01:0);
            if(at>=double(frame_+frames))break;
            const std::uint64_t f=std::max<std::uint64_t>(std::uint64_t(at),frame_);
            for(unsigned t=0;t<tracks;++t){
                const int v=beat_hit(beat_-1,t,step);
                if(!v)continue;
                md::Hit hit;hit.trigger.velocity=std::uint8_t(v);hit.trigger.gate_samples=unsigned(length);
                if(tracks_[t].engine.enqueue_hit(tracks_[t].engine.position()+(f-frame_),hit)){trig_at[t]=int(f-frame_);++hits_;}
            }
            played_.store(count_++<<4|step,std::memory_order_relaxed);
            ++step_;next_+=length;
        }
        float dry[block]{},dsend[block]{},rsend[block]{},voice[block];
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            if(!active_[t])continue;
            k.engine.render(voice,frames);
            if(trig_at[t]>=0){
                const unsigned at=unsigned(trig_at[t]);
                k.amp.process(voice,at);k.amp.trigger(unsigned(length));k.amp.process(voice+at,frames-at);
            }else k.amp.process(voice,frames);
            const float level=levels[t],ds=delay_send[t],rs=reverb_send[t];
            for(unsigned i=0;i<frames;++i){const float y=voice[i];dry[i]+=y*level;dsend[i]+=y*ds;rsend[i]+=y*rs;}
        }
        for(unsigned i=0;i<frames;++i){
            float dl,dr,rl,rr;
            sends_.process(dsend[i],dsend[i],rsend[i],rsend[i],dl,dr,rl,rr);
            gain_+=.002f*(target_-gain_); // click-free volume
            left[i]=limit((dry[i]+dl+rl)*gain_);right[i]=limit((dry[i]+dr+rr)*gain_);
        }
        frame_+=frames;
    }
    // 44.1 -> 48 kHz, linear, as in the bench beat.
    void output_frame(float& left,float& right){
        left=previous_[0]+(current_[0]-previous_[0])*(phase_/160.f);
        right=previous_[1]+(current_[1]-previous_[1])*(phase_/160.f);
        phase_+=147;
        if(phase_>=160){
            phase_-=160;previous_[0]=current_[0];previous_[1]=current_[1];
            if(out_pos_==block){render(out_[0],out_[1],block);out_pos_=0;}
            current_[0]=out_[0][out_pos_];current_[1]=out_[1][out_pos_];++out_pos_;
        }
    }
private:
    // Default SOURCE settings (md-defaults.json), in `suffixes` order.
    inline static constexpr md::Controls sources[tracks]={
        {{64,64,0,0,0,0,0,0}},{{35,7,0,64,127,0,100,90}},{{50,100,7,127,40,64,0,90}},{{0,8,0,127,0,64,64,64}},
        {{50,60,8,127,0,64,64,64}},{{100,50,127,127,0,0,64,64}},{{64,32,64,0,64,0,64,64}},{{32,32,0,0,64,64,64,64}},
        {{50,0,50,64,64,64,64,64}},{{127,0,0,127,0,127,64,64}},{{70,25,50,30,64,32,0,64}},
        {{0,64,32,127,35,14,64,24}},
        {{27,60,14,79,0,5,127,29}},
        {{26,54,26,47,0,86,93,75}},
        {{25,50,127,111,5,4,79,0}},
        {{64,35,100,0,127,100,64,64}},
        {{64,64,10,40,90,80,80,64}},
        {{90,0,72,96,64,64,64,64}},
        {{20,20,127,127,127,80,90,64}}};
    inline static constexpr float levels[tracks]     ={1.f,.75f,1.6f,1.1f,1.1f,.9f,.7f,1.f,.9f,1.1f,.6f, .8f,.65f,.4f,.55f, .8f,.65f,.65f,.6f};
    inline static constexpr float delay_send[tracks] ={0,.08f,.3f,.1f,.2f,.3f,.2f,0,.25f,0,.1f, 0,.1f,.08f,.22f, 0,.1f,.06f,.2f};
    inline static constexpr float reverb_send[tracks]={.03f,.25f,.7f,.1f,.4f,.3f,.35f,.2f,.4f,.4f,.25f, .03f,.2f,.15f,.25f, .04f,.25f,.2f,.3f};
    inline static constexpr float volumes[11]={0,.03f,.05f,.08f,.12f,.18f,.25f,.35f,.48f,.62f,.8f};
    static float limit(float x){ // straight up to 0.7, then bends towards 1
        const float a=std::fabs(x);
        if(a<=.7f)return x;
        const float y=1-.09f/(a-.4f);
        return x<0?-y:y;
    }
    void apply(){
        const std::uint32_t w=wanted_.load(std::memory_order_relaxed);
        if(w==applied_)return;
        applied_=w;
        const unsigned b=w&255,v=w>>8&255,tempo=std::clamp<unsigned>(w>>16&255,BEAT_BPM_MIN,BEAT_BPM_MAX);
        target_=volumes[std::min(v,10u)]*(b==BEATS?.32f:1.f);
        // Keep tails on stop. Dormant engines resume on their own local clock.
        if(b&&b<=BEATS&&b!=beat_){
            for(unsigned t=0;t<tracks;++t){
                const bool on=b<=TRX_BEATS?t<BEAT_EFM_BD:beats[b-1].row[t]!=nullptr;
                if(!on&&active_[t])tracks_[t].amp.reset();
                active_[t]=on;
            }
        }
        if(tempo!=bpm_){bpm_=tempo;sends_.controls(md::delay_defaults,md::reverb_defaults,int(tempo));}
        if(b&&b<=BEATS){if(!beat_){step_=0;next_=double(frame_);}beat_=b;} // a change while playing keeps its place in the bar
        else beat_=0;
    }
    struct Track {
        alignas(64) unsigned char storage[voice_bytes]{};
        md::EfmBd voice;
        md::Engine engine{voice};
        md::Amp amp;
        explicit Track(const char* suffix):voice(storage,sizeof storage,suffix){}
    };
    Track tracks_[tracks]={Track{suffixes[0]},Track{suffixes[1]},Track{suffixes[2]},Track{suffixes[3]},Track{suffixes[4]},Track{suffixes[5]},
                           Track{suffixes[6]},Track{suffixes[7]},Track{suffixes[8]},Track{suffixes[9]},Track{suffixes[10]},
        Track{suffixes[11]},Track{suffixes[12]},Track{suffixes[13]},Track{suffixes[14]},Track{suffixes[15]},Track{suffixes[16]},Track{suffixes[17]},Track{suffixes[18]}};
    bool active_[tracks]{};
    BenchSends sends_;
    std::atomic<std::uint32_t> wanted_{0},played_{0};
    std::uint32_t applied_=0,count_=1;
    unsigned beat_=0,step_=0,bpm_=128,hits_=0;
    std::uint64_t frame_=0;
    double next_=0;
    float gain_=0,target_=0;
    float out_[2][block]{},previous_[2]{},current_[2]{};
    unsigned out_pos_=block,phase_=0;
};
