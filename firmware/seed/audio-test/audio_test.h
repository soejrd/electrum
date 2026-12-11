// SPDX-License-Identifier: MIT
#pragma once
#include "core/efm_bd.h"
#include "core/amp.h"
#include "core/mix_fx.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// BENCH_TRACKS=5 (default): the bench beat. BENCH_TRACKS=16: sixteen-track
// stress kit for the V01 load measurement (build with `make BENCH_TRACKS=16`).
#ifndef BENCH_TRACKS
#define BENCH_TRACKS 5
#endif
// Standalone bench beat: no controller, storage, panel or external clock.
// Two-bar electro pattern at 130 BPM on five TRX voices with their default
// SOURCE settings (md-defaults.json), the default AMP page, and the default
// shared delay and reverb (fx_parameters.h) fed by per-track sends. The default
// filter and resonator pages are exactly transparent (track_fx.cpp bypasses
// both at BASE=0/WIDTH=127), so TrackFx is omitted here to save Seed CPU.
// Large send buffers are supplied by the host so the Seed can place them in SDRAM.

// The shared SendBus algorithm (core/mix_fx.h) with caller-owned fixed buffers
// instead of std::vector, so it fits the Seed without a heap. Output is bit
// identical to the plain per-sample form: control-only factors are computed in
// controls() with the same float expressions, and ring positions wrap with a
// compare instead of `%`. The big delay lines and the small predelay/reverb
// lines are separate buffers so the Seed can put the small ones (44 KB) in
// DTCM and only the delay (176 KB) in SDRAM.
class BenchSends {
public:
    static constexpr unsigned delay_len=22050, pre_len=2048;
    static constexpr unsigned line_sizes[4]={1499,1601,1867,1999};
    static constexpr unsigned line_total=1499+1601+1867+1999;
    static constexpr unsigned delay_floats=2*delay_len;
    static constexpr unsigned reverb_floats=2*pre_len+line_total;
private:
    float *dl_=nullptr,*dr_=nullptr,*pre_l_=nullptr,*pre_r_=nullptr,*lines_[4]{};
    unsigned positions_[4]{};
    float damp_[4]{},feedback_[4]{};
    md::StereoTone delay_tone_,reverb_tone_;
    unsigned position_=0,pre_position_=0,delay_=1,predelay_=0;
    float shelf_=0,shelf_gain_=1;
    // Per-control factors (see process()).
    bool ping_pong_=false;
    float delay_feedback_=0,width_=0,width_left_=1,width_right_=1,delay_volume_=1,delay_to_reverb_=0;
    float reverb_width_=0,reverb_volume_=1;
    static unsigned wrap(unsigned i,unsigned n){return i>=n?i-n:i;}
public:
    void attach(float* delay_memory,float* reverb_memory){
        std::fill_n(delay_memory,delay_floats,0.f);std::fill_n(reverb_memory,reverb_floats,0.f);
        dl_=delay_memory;dr_=dl_+delay_len;pre_l_=reverb_memory;pre_r_=pre_l_+pre_len;
        float* p=pre_r_+pre_len;for(int i=0;i<4;++i){lines_[i]=p;p+=line_sizes[i];}
    }
    void controls(const md::FxValues& delay,const md::FxValues& reverb,int bpm){
        delay_=std::clamp(unsigned(std::lround(44100.*60/bpm*delay[0]/32.)),1u,delay_len-1);
        predelay_=std::min(pre_len-1,unsigned(std::lround(11025.f*reverb[0]/127.f)));
        delay_tone_.controls(delay[4],delay[5]);reverb_tone_.controls(reverb[4],reverb[5]);
        shelf_=1-std::exp(-6.2831853f*(200*std::pow(80.f,reverb[2]/127.f))/44100);
        shelf_gain_=.05f+.95f*reverb[3]/127.f;
        float t60=.1f*std::pow(100.f,reverb[1]/127.f);
        for(int i=0;i<4;++i)feedback_[i]=std::pow(.001f,line_sizes[i]/(t60*44100));
        ping_pong_=delay[1]!=0;
        delay_feedback_=.97f*delay[3]/127.f;
        width_=std::clamp((delay[2]-64)/63.f,-1.f,1.f);
        width_left_=std::sqrt(1-width_);width_right_=std::sqrt(1+width_);
        delay_volume_=delay[7]/100.f;
        delay_to_reverb_=float(delay[6]);
        reverb_width_=float(reverb[6]);reverb_volume_=reverb[7]/100.f;
    }
    void process(float dl,float dr,float rl,float rr,float& delay_l,float& delay_r,float& reverb_l,float& reverb_r){
        const unsigned read=wrap(position_+delay_len-delay_,delay_len);
        float wet_l=delay_tone_.process(dl_[read],0),wet_r=delay_tone_.process(dr_[read],1);
        dl_[position_]=std::clamp(dl+(ping_pong_?wet_r:wet_l)*delay_feedback_,-8.f,8.f);
        dr_[position_]=std::clamp(dr+(ping_pong_?wet_l:wet_r)*delay_feedback_,-8.f,8.f);
        position_=wrap(position_+1,delay_len);
        float mid=(wet_l+wet_r)*.5f;
        if(ping_pong_){float side=(wet_l-wet_r)*.5f*width_;delay_l=mid+side;delay_r=mid-side;}
        else {delay_l=mid*width_left_;delay_r=mid*width_right_;}
        delay_l*=delay_volume_;delay_r*=delay_volume_;
        rl+=delay_l*delay_to_reverb_/127.f;rr+=delay_r*delay_to_reverb_/127.f;
        rl=reverb_tone_.process(rl,0);rr=reverb_tone_.process(rr,1);
        pre_l_[pre_position_]=rl;pre_r_[pre_position_]=rr;
        const unsigned pre_read=wrap(pre_position_+pre_len-predelay_,pre_len);rl=pre_l_[pre_read];rr=pre_r_[pre_read];pre_position_=wrap(pre_position_+1,pre_len);
        float a[4];for(int i=0;i<4;++i){float v=lines_[i][positions_[i]];damp_[i]+=shelf_*(v-damp_[i]);a[i]=damp_[i]+(v-damp_[i])*shelf_gain_;}
        float h[4]={(a[0]+a[1]+a[2]+a[3])*.5f,(a[0]-a[1]+a[2]-a[3])*.5f,(a[0]+a[1]-a[2]-a[3])*.5f,(a[0]-a[1]-a[2]+a[3])*.5f};
        for(int i=0;i<4;++i){lines_[i][positions_[i]]=std::clamp((i%2?rr:rl)*.25f+h[i]*feedback_[i],-8.f,8.f);positions_[i]=wrap(positions_[i]+1,line_sizes[i]);}
        float left=(a[0]+a[2])*.7f,right=(a[1]+a[3])*.7f;mid=(left+right)*.5f;
        float side=(left-right)*.5f*reverb_width_/127.f;
        reverb_l=(mid+side)*reverb_volume_;reverb_r=(mid-side)*reverb_volume_;
    }
};

#if BENCH_TRACKS==16
namespace bench16 {
// Velocity 100 on every downbeat for all tracks, and once per beat per track,
// offset by one sixteenth per track.
struct Pattern { std::uint8_t v[16][32]; };
constexpr Pattern make_pattern(){
    Pattern p{};
    for(unsigned t=0;t<16;++t)for(unsigned s=0;s<32;++s)p.v[t][s]=(s%16==0||(s+t)%4==0)?100:0;
    return p;
}
inline constexpr Pattern dense=make_pattern();
}
#endif

class AudioTest {
public:
    static constexpr int bpm=130;
    static constexpr unsigned steps=32; // two bars of sixteenths
    static constexpr double samples_per_step=44100.*60/bpm/4; // ~5088.46
#if BENCH_TRACKS==16
    // Sixteen-track stress kit (V01 load): twelve TRX, one EFM and three PI
    // voices with their default SOURCE settings, every track retriggered on
    // every beat (staggered by one sixteenth per track) and all sixteen together
    // on each downbeat, so every voice is always sounding.
    static constexpr unsigned tracks=16;
    inline static constexpr const char* suffixes[tracks]={"TRX_BD","TRX_SD","TRX_CP","TRX_CH","TRX_OH","TRX_CB","TRX_CL","TRX_CY",
                                                         "TRX_MA","TRX_RS","TRX_XT","TRX_B2","EFM_HH","PI_BD","PI_SD","PI_MT"};
    inline static constexpr const std::uint8_t (&pattern)[tracks][steps]=bench16::dense.v;
    // Default SOURCE values from md-defaults.json; unused controls 64.
    inline static constexpr md::Controls sources[tracks]={
        {{64,64,0,0,0,0,0,0}},{{35,7,0,64,127,0,100,90}},{{50,100,7,127,40,64,0,90}},{{0,8,0,127,0,64,64,64}},
        {{50,60,8,127,0,64,64,64}},{{100,50,127,127,0,0,64,64}},{{64,32,64,0,64,0,64,64}},{{127,0,0,127,0,127,64,64}},
        {{32,32,0,0,64,64,64,64}},{{50,0,50,64,64,64,64,64}},{{70,25,50,30,64,32,0,64}},{{60,65,41,62,91,44,56,58}},
        {{26,54,26,47,0,86,93,75}},{{64,35,100,0,127,100,64,64}},{{64,64,10,40,90,80,80,64}},{{20,20,127,127,127,80,90,64}},
    };
    // Mix: dry level, delay send, reverb send.
    inline static constexpr float levels[tracks]={.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f,.3f};
    inline static constexpr float delay_send[tracks]={0,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,0,.1f,.1f};
    inline static constexpr float reverb_send[tracks]={.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f,.1f};
    static constexpr float master=.5f;
    static constexpr std::size_t voice_bytes=12288; // largest here: PI voices, ~10.9 KB
#else
    static constexpr unsigned tracks=5;
    // Step velocities, 0 = rest. Rows: BD, SD, CP, CH, OH.
    inline static constexpr std::uint8_t pattern[tracks][steps]={
        // |1 . . . 2 . . . 3 . . . 4 . . . |1 . . . 2 . . . 3 . . . 4 . . . |
        {127,0,0,110, 0,0,120,0, 0,0,115,0, 0,0,0,0,    127,0,0,110, 0,0,120,0, 0,0,115,0, 0,90,0,100},
        {0,0,0,0, 110,0,0,0, 0,0,0,0, 110,0,0,0,        0,0,0,0, 110,0,0,0, 0,0,0,45, 110,0,60,0},
        {0,0,0,0, 0,0,0,0, 0,0,0,0, 120,0,0,0,          0,0,0,0, 0,0,0,0, 0,0,0,0, 120,0,0,90},
        {100,0,60,0, 90,0,60,40, 100,0,60,0, 90,0,0,60, 100,0,60,0, 90,0,60,40, 100,0,60,0, 90,40,60,0},
        {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,90,0,           0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0},
    };
    // Default SOURCE values from md-defaults.json (imported MDKit defaults).
    inline static constexpr md::Controls sources[tracks]={
        {{64,64,0,0,0,0,0,0}},       // TRX_BD
        {{35,7,0,64,127,0,100,90}},  // TRX_SD
        {{50,100,7,127,40,64,0,90}}, // TRX_CP
        {{0,8,0,127,0,64,64,64}},    // TRX_CH (5 controls; rest unused, 64)
        {{50,60,8,127,0,64,64,64}},  // TRX_OH (5 controls; rest unused, 64)
    };
    inline static constexpr const char* suffixes[tracks]={"TRX_BD","TRX_SD","TRX_CP","TRX_CH","TRX_OH"};
    // Mix: dry level, delay send, reverb send.
    inline static constexpr float levels[tracks]={1.0f,.75f,.65f,.35f,.35f};
    inline static constexpr float delay_send[tracks]={0,.15f,.45f,.10f,.20f};
    inline static constexpr float reverb_send[tracks]={.05f,.35f,.45f,.10f,.30f};
    static constexpr float master=.75f;
    static constexpr std::size_t voice_bytes=16384;
#endif
    // Optional cycle profile of render(): one voice and one Amp stage per track,
    // then the shared sends. Off (no clock) on the desktop; the Seed passes the
    // DWT cycle counter. Totals add up per stage; `worst` is the longest single
    // 32-frame render of that stage. The host reads and clears it.
    static constexpr unsigned stage_sends=2*tracks,stages=2*tracks+1;
    struct Profile { std::uint64_t cycles[stages]{}; std::uint32_t worst[stages]{}; std::uint32_t renders=0; };
    using Clock=std::uint32_t(*)();
    Clock clock=nullptr;
    Profile profile;
    // How many tracks (from the first) to render. Another thread may write
    // this; render() applies it at its next block. A track that joins restarts
    // its engine and Amp and follows the pattern from that block on.
    volatile unsigned requested_tracks=tracks;
    unsigned active_tracks() const { return active_; }
private:
    void lap(unsigned stage,std::uint32_t& last){
        if(!clock)return;
        const std::uint32_t now=clock(),spent=now-last;
        profile.cycles[stage]+=spent;profile.worst[stage]=std::max(profile.worst[stage],spent);last=now;
    }
    struct Track {
        alignas(64) unsigned char storage[voice_bytes]{};
        md::EfmBd voice;
        md::Engine engine{voice};
        md::Amp amp;
        explicit Track(const char* suffix):voice(storage,sizeof storage,suffix){}
    };
#if BENCH_TRACKS==16
    Track tracks_[tracks]={Track{suffixes[0]},Track{suffixes[1]},Track{suffixes[2]},Track{suffixes[3]},Track{suffixes[4]},
                           Track{suffixes[5]},Track{suffixes[6]},Track{suffixes[7]},Track{suffixes[8]},Track{suffixes[9]},
                           Track{suffixes[10]},Track{suffixes[11]},Track{suffixes[12]},Track{suffixes[13]},Track{suffixes[14]},
                           Track{suffixes[15]}};
#else
    Track tracks_[tracks]={Track{suffixes[0]},Track{suffixes[1]},Track{suffixes[2]},Track{suffixes[3]},Track{suffixes[4]}};
#endif
    BenchSends sends_;
    static constexpr unsigned block=32;
    float out_[2][block]{};
    unsigned out_pos_=block;
    std::uint64_t frame_=0,step_count_=0;
    unsigned active_=tracks;
    std::uint64_t offset_[tracks]{}; // engine frame 0 of each track, in output frames
    unsigned hits_=0;
    float previous_[2]{},current_[2]{};
    unsigned phase_=0;
    std::uint64_t step_frame(std::uint64_t n)const{return std::uint64_t(std::llround(double(n)*samples_per_step));}
public:
    // `delay_memory` must hold BenchSends::delay_floats floats and `reverb_memory`
    // BenchSends::reverb_floats; both must outlive this object.
    bool init(float* delay_memory,float* reverb_memory) {
        if(!delay_memory||!reverb_memory)return false;
        sends_.attach(delay_memory,reverb_memory);
        sends_.controls(md::delay_defaults,md::reverb_defaults,bpm);
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            if(!k.voice.ready()||md::EfmBd::required_bytes(suffixes[t])>voice_bytes)return false;
            k.amp.controls(md::amp_defaults,bpm);
            if(!k.engine.enqueue_base(0,sources[t]))return false;
        }
        return true;
    }
    unsigned hits() const { return hits_; }
    // Render `frames` (<= block) 44.1 kHz stereo frames. Hits are sample-timed
    // inside the block, so the result does not depend on the block size.
    void render(float* left,float* right,unsigned frames) {
        if(const unsigned want=std::min<unsigned>(unsigned(requested_tracks),tracks);want!=active_){
            for(unsigned t=active_;t<want;++t){
                Track& k=tracks_[t];
                k.engine.reset();k.engine.enqueue_base(0,sources[t]);k.amp.reset();offset_[t]=frame_;
            }
            active_=want;
        }
        int trig_at[tracks];
        std::fill_n(trig_at,tracks,-1);
        const unsigned gate=unsigned(samples_per_step); // default LEN: one step
        while(step_frame(step_count_)<frame_+frames){
            const std::uint64_t at=step_frame(step_count_);
            const unsigned step=unsigned(step_count_%steps);
            for(unsigned t=0;t<active_;++t){
                std::uint8_t v=pattern[t][step];
                if(!v)continue;
                md::Hit hit;
                hit.trigger.velocity=v;
                hit.trigger.gate_samples=gate;
                if(tracks_[t].engine.enqueue_hit(at-offset_[t],hit))trig_at[t]=int(at-frame_);
            }
            ++step_count_;
        }
        float dry[block]{},dsend[block]{},rsend[block]{},voice[block];
        std::uint32_t last=clock?clock():0;
        if(clock)++profile.renders;
        for(unsigned t=0;t<active_;++t){
            Track& k=tracks_[t];
            const unsigned before=k.engine.hits();
            k.engine.render(voice,frames);
            lap(2*t,last);
            const bool hit=k.engine.hits()!=before;
            hits_+=k.engine.hits()-before;
            for(unsigned i=0;i<frames;++i){
                if(hit&&int(i)==trig_at[t])k.amp.trigger(gate);
                float y=k.amp.process(voice[i]);
                dry[i]+=y*levels[t];dsend[i]+=y*delay_send[t];rsend[i]+=y*reverb_send[t];
            }
            lap(2*t+1,last);
        }
        for(unsigned i=0;i<frames;++i){
            float dl,dr,rl,rr;
            sends_.process(dsend[i],dsend[i],rsend[i],rsend[i],dl,dr,rl,rr);
            left[i]=std::clamp((dry[i]+dl+rl)*master,-1.f,1.f);
            right[i]=std::clamp((dry[i]+dr+rr)*master,-1.f,1.f);
        }
        lap(stage_sends,last);
        frame_+=frames;
    }
    // One 44.1 kHz stereo frame, served from an internal 32-frame block.
    void engine_frame(float& left,float& right) {
        if(out_pos_==block){render(out_[0],out_[1],block);out_pos_=0;}
        left=out_[0][out_pos_];right=out_[1][out_pos_];++out_pos_;
    }
    // Rational linear 44.1 -> 48 kHz bench-output adapter. DSP stays at 44.1k.
    // Start with silence and advance exactly 147 engine samples / 160 outputs.
    void output_frame(float& left,float& right) {
        left=previous_[0]+(current_[0]-previous_[0])*(phase_/160.f);
        right=previous_[1]+(current_[1]-previous_[1])*(phase_/160.f);
        phase_+=147;
        if(phase_>=160){phase_-=160;previous_[0]=current_[0];previous_[1]=current_[1];engine_frame(current_[0],current_[1]);}
    }
};
