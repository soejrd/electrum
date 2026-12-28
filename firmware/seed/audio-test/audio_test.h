// SPDX-License-Identifier: MIT
#pragma once
#include "core/efm_bd.h"
#include "core/amp.h"
#include "core/mix_fx.h"
#include "core/track_fx.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// BENCH_TRACKS=5 (default): the bench beat. BENCH_TRACKS=16: sixteen-track
// stress kit for the V01 load measurement (build with `make BENCH_TRACKS=16`).
#ifndef BENCH_TRACKS
#define BENCH_TRACKS 5
#endif
// BENCH_CHAIN=1 runs the full per-track chain (filter/resonator, FX insert,
// two LFOs, Amp) with the settings in chain_settings(); default on for the
// sixteen-track kit. 0 keeps the voice -> Amp -> sends bench.
// BENCH_LISTEN=1 (with BENCH_TRACKS=16): a listening build. Four tracks
// (BD, SD, CP, CH) at a lower master, no resonator, insert drive off, and the
// chain filter switched on and off every bar (on in odd bars: 1, 3, ...).
// BENCH_BLOCK: engine frames per render() (default 32). Larger blocks spread
// the fixed per-track work of a render over more frames; the Seed callback
// then grows with it (main.cpp).
#ifndef BENCH_BLOCK
#define BENCH_BLOCK 32
#endif
#ifndef BENCH_LISTEN
#define BENCH_LISTEN 0
#endif
#ifndef BENCH_CHAIN
#define BENCH_CHAIN (BENCH_TRACKS==16)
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
template<unsigned delay_length,unsigned pre_length> class FixedSends {
public:
    static constexpr unsigned delay_len=delay_length, pre_len=pre_length;
    static constexpr bool long_pre=pre_len>2048;    // then the predelay is with the delay lines
    static constexpr unsigned line_sizes[4]={1499,1601,1867,1999};
    static constexpr unsigned line_total=1499+1601+1867+1999;
    static constexpr unsigned delay_floats=2*delay_len+(long_pre?2*pre_len:0);
    static constexpr unsigned reverb_floats=(long_pre?0:2*pre_len)+line_total;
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
        dl_=delay_memory;dr_=dl_+delay_len;pre_l_=long_pre?dr_+delay_len:reverb_memory;pre_r_=pre_l_+pre_len;
        float* p=long_pre?reverb_memory:pre_r_+pre_len;for(int i=0;i<4;++i){lines_[i]=p;p+=line_sizes[i];}
    }
    void tempo(const md::FxSound& delay,int bpm){
        delay_=std::clamp(unsigned(std::lround(44100.*60/bpm*delay[0]/32.)),1u,delay_len-1);
    }
    void controls(const md::FxValues& delay,const md::FxValues& reverb,int bpm){controls(md::exact(delay),md::exact(reverb),bpm);}
    void controls(const md::FxSound& delay,const md::FxSound& reverb,int bpm){
        tempo(delay,bpm);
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
using BenchSends=FixedSends<22050,2048>;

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
    static constexpr float master=.2f; // headphone amp is on and has no volume control;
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
    // Optional cycle profile of render(): per track the voice, the filter and
    // resonator with the LFOs (stage_fx), the FX insert (stage_insert) and the
    // Amp with the mix (stage_amp), then the shared sends. Off (no clock) on the
    // desktop; the Seed passes the DWT cycle counter. Totals add up per stage;
    // `worst` is the longest single 32-frame render of that stage. The host
    // reads and clears it.
    static constexpr unsigned stage_voice=0,stage_fx=1,stage_insert=2,stage_amp=3,stage_mod=4,stages_per_track=5;
    static constexpr unsigned stage_sends=stages_per_track*tracks,stages=stage_sends+1;
    static constexpr bool chain=BENCH_CHAIN!=0;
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
        md::TrackFx fx;
        md::TrackInsert insert;
        md::Lfo lfo[2];
        md::FxValues amp_modulated=md::amp_defaults;
        md::FxValues filter=md::filter_defaults,reson=md::resonator_defaults,amp_values=md::amp_defaults,insert_values=md::track_fx_defaults;
        explicit Track(const char* suffix):voice(storage,sizeof storage,suffix){}
    };
    // Chain kit: every track sweeps its filter with the envelope (moderate
    // resonance, filter drive off), LFO1 (sine) moves the filter base and LFO2
    // (triangle) the pan, the FX insert drives through the four types in turn,
    // and three tracks ring a resonator (modal, string, chord).
    static void chain_settings(unsigned t,Track& k){
        k.filter={{20,70,40,0,0,50,90,0}};
        k.reson=md::resonator_defaults;
        if(t==3){k.reson[0]=4;k.reson[3]=64;}
        if(t==9){k.reson[0]=1;k.reson[3]=64;}
        if(t==11){k.reson[0]=3;k.reson[3]=64;}
        k.insert_values={{0,40,64,0,0,64,int(t%4),0}};
        if(BENCH_LISTEN){k.reson=md::resonator_defaults;k.insert_values=md::track_fx_defaults;}
        k.amp_values=md::amp_defaults;
        md::FxValues l1=md::lfo_defaults,l2=md::lfo_defaults;
        l1[4]=1;l1[7]=100;l2[4]=0;l2[0]=70;l2[7]=110;
        k.lfo[0].controls(l1,bpm);k.lfo[1].controls(l2,bpm);
        k.lfo[0].reset(2*t+1);k.lfo[1].reset(2*t+2);
        k.fx.controls(k.filter,k.reson);k.fx.reset();k.insert.controls(k.insert_values);k.insert.reset();
    }
    // Every 16 frames, as the instrument does: LFO1 -> filter BASE, LFO2 -> pan.
    static void chain_modulate(Track& k,bool filter_on=true){
        md::FxValues f=filter_on?k.filter:md::filter_defaults,a=k.amp_values;
        if(filter_on)f[0]=std::clamp(f[0]+int(std::lround(k.lfo[0].last())),0,127); // dry bars stay fully bypassed
        a[6]=std::clamp(a[6]+int(std::lround(k.lfo[1].last())),0,127);
        k.fx.controls(f,k.reson);
        if(a!=k.amp_modulated){k.amp.controls(a,bpm);k.amp_modulated=a;}
    }
#if BENCH_TRACKS==16
    Track tracks_[tracks]={Track{suffixes[0]},Track{suffixes[1]},Track{suffixes[2]},Track{suffixes[3]},Track{suffixes[4]},
                           Track{suffixes[5]},Track{suffixes[6]},Track{suffixes[7]},Track{suffixes[8]},Track{suffixes[9]},
                           Track{suffixes[10]},Track{suffixes[11]},Track{suffixes[12]},Track{suffixes[13]},Track{suffixes[14]},
                           Track{suffixes[15]}};
#else
    Track tracks_[tracks]={Track{suffixes[0]},Track{suffixes[1]},Track{suffixes[2]},Track{suffixes[3]},Track{suffixes[4]}};
#endif
    BenchSends sends_;
    static constexpr unsigned block=BENCH_BLOCK;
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
            if(chain)chain_settings(t,k);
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
                if(chain)chain_settings(t,k);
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
            const unsigned stage=stages_per_track*t;
            lap(stage+stage_voice,last);
            const bool hit=k.engine.hits()!=before;
            hits_+=k.engine.hits()-before;
            if(chain){
                // Stage by stage over the block (same per-sample order as the
                // instrument: resonator, filter, insert, Amp).
                // TrackFx runs in spans between control points (every 16
                // frames and the hit), same result as per-sample processing.
                for(unsigned i=0;i<frames;){
                    const bool at_hit=hit&&int(i)==trig_at[t];
                    unsigned end=std::min<unsigned>(frames,i+16-unsigned((frame_+i)&15u));
                    if(hit&&trig_at[t]>int(i)&&unsigned(trig_at[t])<end)end=unsigned(trig_at[t]);
                    k.lfo[0].tick();k.lfo[1].tick();
                    if(at_hit){k.fx.trigger(60);k.lfo[0].trigger();k.lfo[1].trigger();}
                    if(((frame_+i)&15u)==0||at_hit)chain_modulate(k,!BENCH_LISTEN||((step_count_-1)/16)%2==0);
                    for(unsigned j=i+1;j<end;++j){k.lfo[0].tick();k.lfo[1].tick();}
                    lap(stage+stage_mod,last); // LFOs and control updates
                    k.fx.process(voice+i,end-i);
                    lap(stage+stage_fx,last);  // resonator, filter coefficients and filter
                    i=end;
                }
                k.insert.process(voice,frames);
                lap(stage+stage_insert,last);
            }
            // Amp per block, split at the hit (same as triggering per sample).
            if(hit&&trig_at[t]>=0){
                const unsigned at=unsigned(trig_at[t]);
                k.amp.process(voice,at);k.amp.trigger(gate);k.amp.process(voice+at,frames-at);
            }
            else k.amp.process(voice,frames);
            {
                const float level=levels[t],ds=delay_send[t],rs=reverb_send[t];
                for(unsigned i=0;i<frames;++i){const float y=voice[i];dry[i]+=y*level;dsend[i]+=y*ds;rsend[i]+=y*rs;}
            }
            lap(stage+stage_amp,last);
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
