#pragma once
// Plays the shared beats (firmware/g0/common/beats.h) on TRX, EFM and PI voices.
// No hardware access: the same class runs in the desktop test.
#include "../audio-test/audio_test.h" // BenchSends: shared delay and reverb
#include "../../g0/common/beats.h"
#include "pattern_grid.h"
#include <atomic>
#include <cstring>

// BEAT_PROFILE=1 times each stage of render() with the clock the host supplies.
// Off, the laps compile to nothing.
#ifndef BEAT_PROFILE
#define BEAT_PROFILE 0
#endif

// BEAT_TRACK_REST=0 keeps silent tracks working, to compare against.
#ifndef BEAT_TRACK_REST
#define BEAT_TRACK_REST 1
#endif

class BeatPlayer {
public:
    static constexpr unsigned tracks=BEAT_TRACKS,block=64;
    static constexpr std::size_t voice_bytes=12288;
    inline static constexpr const char* suffixes[tracks]={"TRX_BD","TRX_SD","TRX_CP","TRX_CH","TRX_OH","TRX_CB","TRX_CL","TRX_MA","TRX_RS","TRX_CY","TRX_XT",
        "EFM_BD","EFM_SD","EFM_HH","EFM_XT","PI_BD","PI_SD","PI_MA","PI_MT"};
    // Beat number that plays `own` instead of a built-in beat, without track effects.
    static constexpr unsigned own_beat=BEATS+1;
    PatternGrid own;
    // The voice behind each of the sixteen tracks of `own`, and the way back (-1 = none).
    static constexpr unsigned own_voice(unsigned track){return track<15?track:unsigned(BEAT_PI_MT);}
    static constexpr int own_track(unsigned voice){return voice<15?int(voice):voice==BEAT_PI_MT?15:-1;}
    // Request from another thread, applied at the next block. beat 0 = stop, 1..23.
    struct Request { std::uint8_t beat=0,volume=5; std::uint16_t bpm=128; };
    void request(Request r){ wanted_.store(std::uint32_t(r.beat)|std::uint32_t(r.volume)<<8|std::uint32_t(r.bpm)<<16,std::memory_order_relaxed); }
    // Counts played steps; the low four bits are the step now sounding.
    std::uint32_t steps_played() const { return played_.load(std::memory_order_relaxed); }
    unsigned hits() const { return hits_; }
    // For the desktop test: adds the FX tracks whose effects rest now, and all of them.
    void count_resting(unsigned& resting,unsigned& total)const{
        if(wet_)for(unsigned t=0;t<tracks;++t)if(active_[t]){++total;resting+=fx_[slot(t)].silence>=rest_after;}
    }

    // Per track, then the shared stages. `setup` is kit changes and triggers.
    enum Stage { stage_voice,stage_mod,stage_filter,stage_insert,stage_amp,stage_mix,track_stages };
    static constexpr unsigned stage_setup=tracks*track_stages,stage_sends=stage_setup+1,stage_master=stage_setup+2,stages=stage_setup+3;
#if BEAT_PROFILE
    struct Profile { std::uint64_t total[stages]{}; std::uint32_t worst[stages]{},worst_render=0,renders=0,worst_step=0; };
    std::uint32_t (*clock)()=nullptr;
    // The main loop asks for a swap, waits for it, then reads and clears the idle copy.
    std::atomic<bool> swap_profile{false};
    Profile& idle_profile(){ return profiles_[live_^1u]; }
#endif
    bool init(float* delay_memory,float* reverb_memory){
        // Cache the exact equal-power pan law once, outside audio.
        md::Amp pan;
        for(int i=0;i<128;++i){
            auto a=md::amp_defaults;a[6]=i;pan.controls(a,128);
            pans_[i]={pan.left,pan.right};
        }
        auto master=md::master_defaults,comp=md::compressor_defaults;
        master[1]=6;comp[0]=87;comp[7]=96;
        master_.controls(master,comp);
        for(unsigned i=0;i<fx_tracks;++i)fx_[i].init(i,bpm_);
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
        profile_start();
        apply();
        if(beat_!=own_beat)own.turn();
        int trig_at[tracks];std::fill_n(trig_at,tracks,-1);
        const double length=44100.*60/bpm_/4;
        while(beat_){
            const unsigned step=step_&15;
            const bool mine=beat_==own_beat;
            const unsigned swing=mine?own.sides[own.live.load(std::memory_order_relaxed)].swing.load(std::memory_order_relaxed):beats[beat_-1].swing;
            const double at=next_+(step&1?length*swing*.01:0);
            if(at>=double(frame_+frames))break;
            if(mine&&step==0)own.turn();
            const std::uint64_t f=std::max<std::uint64_t>(std::uint64_t(at),frame_);
            for(unsigned t=0;t<tracks;++t){
                const int lane=mine?own_track(t):0,v=lane<0?0:mine?own.hit(unsigned(lane),step):beat_hit(beat_-1,t,step);
                if(!v)continue;
                md::Hit hit;hit.trigger.velocity=std::uint8_t(v);hit.trigger.gate_samples=unsigned(length);
                if(tracks_[t].engine.enqueue_hit(tracks_[t].engine.position()+(f-frame_),hit)){trig_at[t]=int(f-frame_);++hits_;}
            }
            played_.store(count_++<<4|step,std::memory_order_relaxed);
            ++step_;next_+=length;
        }
        lap(stage_setup);
        float dry[block]{},dsend[block]{},rsend[block]{},voice[block];
        float dry_r[block]{},dsend_r[block]{},rsend_r[block]{};
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            if(!active_[t])continue;
            const unsigned stage=t*track_stages;
            unsigned start=0;
            // Start the chain on its first note. A dormant slot has no tail.
            if(wet_&&!fx_[slot(t)].started){
                if(trig_at[t]<0){
                    k.engine.render(voice,frames);
                    fx_[slot(t)].wait(frames);
                    lap(stage+stage_voice);
                    continue;
                }
                start=unsigned(trig_at[t]);
                fx_[slot(t)].started=true;
            }
            k.engine.render(voice,frames);
            lap(stage+stage_voice);
            const bool hit=trig_at[t]>=0;
            if(BEAT_TRACK_REST&&!wet_&&!hit&&k.amp.idle())continue; // adds exact zero
            bool silent=false;
            if(BEAT_TRACK_REST&&wet_){
                // Rest filter, drive and mix after a silent voice and their own
                // tail. The LFOs and the AMP envelope keep time; a hit or a late
                // PI MA grain wakes the rest from where it stopped.
                auto& chain=fx_[slot(t)];
                silent=!hit&&quiet(voice,frames);
                if(silent&&chain.silence>=rest_after){
                    chain.wait(frames);
                    lap(stage+stage_mod);
                    if(!k.amp.idle())k.amp.process(voice,frames);
                    lap(stage+stage_amp);
                    continue;
                }
            }
            // Only filter coefficients and pan vary at control boundaries.
            // Retain the pan spans while drive and AMP run over whole blocks.
            struct Span {unsigned end; Panorama pan;};
            Span spans[block/16+2];
            unsigned count=0;
            if(wet_){
                auto& chain=fx_[slot(t)];
                if(start)chain.advance(start);
                for(unsigned i=start;i<frames;){
                    unsigned end=std::min(frames,i+16-unsigned((frame_+i)&15));
                    if(trig_at[t]>int(i))end=std::min(end,unsigned(trig_at[t]));
                    chain.modulate(end-i,int(i)==trig_at[t],((frame_+i)&15)==0);
                    lap(stage+stage_mod);
                    chain.filter.process(voice+i,end-i);
                    lap(stage+stage_filter);
                    spans[count++]={end,pans_[chain.last_pan]};
                    i=end;
                }
                chain.insert.process(voice+start,frames-start);
                if(silent&&chain.filter.envelope_done()&&quiet(voice,frames))chain.silence+=frames;
                else chain.silence=0;
                lap(stage+stage_insert);
            }
            if(trig_at[t]>=0){
                const unsigned at=unsigned(trig_at[t]);
                k.amp.process(voice,at);k.amp.trigger(unsigned(length));k.amp.process(voice+at,frames-at);
            }else k.amp.process(voice,frames);
            lap(stage+stage_amp);
            const float level=levels[t],ds=delay_send[t],rs=reverb_send[t];
            if(wet_){
                unsigned i=start;
                for(unsigned j=0;j<count;++j){
                    const auto pan=spans[j].pan;
                    for(;i<spans[j].end;++i){
                        const float l=voice[i]*pan.left*level,r=voice[i]*pan.right*level;
                        dry[i]+=l;dry_r[i]+=r;
                        dsend[i]+=l*ds;dsend_r[i]+=r*ds;
                        rsend[i]+=l*rs;rsend_r[i]+=r*rs;
                    }
                }
                lap(stage+stage_mix);
                continue;
            }
            for(unsigned i=0;i<frames;++i){const float y=voice[i];dry[i]+=y*level;dsend[i]+=y*ds;rsend[i]+=y*rs;}
            lap(stage+stage_mix);
        }
        for(unsigned i=0;i<frames;++i){
            float dl,dr,rl,rr;
            sends_.process(dsend[i],wet_?dsend_r[i]:dsend[i],rsend[i],wet_?rsend_r[i]:rsend[i],dl,dr,rl,rr);
            left[i]=dry[i]+dl+rl;
            right[i]=(wet_?dry_r[i]:dry[i])+dr+rr;
            if(wet_){left[i]*=.2f;right[i]*=.2f;}
        }
        lap(stage_sends);
        if(wet_)master_.process(left,right,frames);
        for(unsigned i=0;i<frames;++i){
            gain_+=.002f*(target_-gain_);
            left[i]=limit(left[i]*gain_);right[i]=limit(right[i]*gain_);
        }
        frame_+=frames;
        lap(stage_master);
        profile_end();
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
#if BEAT_PROFILE
    Profile profiles_[2];
    unsigned live_=0;
    std::uint32_t lap_at_=0,spent_[stages]{};
    void profile_start(){
        if(swap_profile.load(std::memory_order_acquire)){live_^=1u;swap_profile.store(false,std::memory_order_release);}
        std::fill_n(spent_,stages,0u);lap_at_=clock?clock():0;
    }
    __attribute__((noinline)) void lap(unsigned stage){
        const std::uint32_t now=clock?clock():0;
        spent_[stage]+=now-lap_at_;lap_at_=now;
    }
    void profile_end(){
        Profile& p=profiles_[live_];std::uint32_t sum=0;
        for(unsigned i=0;i<stages;++i){p.total[i]+=spent_[i];sum+=spent_[i];}
        ++p.renders;
        if(sum>p.worst_render){p.worst_render=sum;p.worst_step=played_.load(std::memory_order_relaxed)&15;std::copy_n(spent_,stages,p.worst);}
    }
#else
    void profile_start(){}
    void lap(unsigned){}
    void profile_end(){}
#endif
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
    static constexpr unsigned rest_after=1024; // samples, 23 ms
    // All below -90 dB. Integer compares; float ones are slow on the Seed.
    static bool quiet(const float* x,unsigned n){
        for(unsigned i=0;i<n;++i){
            std::uint32_t bits;std::memcpy(&bits,x+i,4);
            if((bits&0x7fffffffu)>0x38000000u)return false;
        }
        return true;
    }
    static float limit(float x){ // straight up to 0.7, then bends towards 1
        const float a=std::fabs(x);
        if(a<=.7f)return x;
        const float y=1-.09f/(a-.4f);
        return x<0?-y:y;
    }
    void apply(){
        if(own.restart.exchange(false,std::memory_order_acq_rel)&&beat_){step_=0;next_=double(frame_);}
        const std::uint32_t w=wanted_.load(std::memory_order_relaxed);
        if(w==applied_)return;
        applied_=w;
        const unsigned b=w&255,v=w>>8&255,tempo=std::clamp<unsigned>(w>>16,b==own_beat?30:BEAT_BPM_MIN,b==own_beat?300:BEAT_BPM_MAX);
        target_=volumes[std::min(v,10u)]*(b==STRESS_BEAT?.32f:1.f);
        // Keep tails on stop. Dormant engines resume on their own local clock.
        if(b&&b<=own_beat&&b!=beat_){
            const bool wet=b>=FIRST_FX&&b<=BEATS;
            if(wet_!=wet){
                wet_=wet;
                master_.reset();
            }
            for(unsigned t=0;t<tracks;++t){
                const bool on=b==own_beat?own_track(t)>=0:b<=TRX_BEATS?t<BEAT_EFM_BD:beats[b-1].row[t]!=nullptr;
                if(!on&&active_[t])tracks_[t].amp.reset();
                if(on&&wet_){
                    auto& x=fx_[slot(t)];
                    if(x.owner!=t||!active_[t]||!beat_||beat_<FIRST_FX||beat_>BEATS){
                        x.begin(t);
                        tracks_[t].amp.reset();
                    }
                }
                active_[t]=on;
            }
        }
        if(tempo!=bpm_){bpm_=tempo;for(auto& x:fx_)x.tempo(tempo);sends_.tempo(md::exact(md::delay_defaults),int(tempo));}
        if(b&&b<=own_beat){if(!beat_){step_=0;next_=double(frame_);}beat_=b;} // a change while playing keeps its place in the bar
        else beat_=0;
    }
    // FX Eight substitutes TRX XT and CL for PI BD and SD. These pairs
    // never play together in an FX pattern. Clear state when a slot changes hands.
    static constexpr unsigned slot(unsigned t){
        return t==BEAT_XT?4u:t==BEAT_CL?5u:t-BEAT_EFM_BD;
    }
    static constexpr unsigned fx_tracks=tracks-BEAT_EFM_BD;
    struct Panorama {float left,right;};
    Panorama pans_[128];
    struct Chain {
        inline static constexpr md::FxValues preset={{12,92,32,0,0,50,86,0}};
        md::TrackFx filter;
        md::TrackInsert insert;
        md::Lfo sweep,pan;
        md::FxValues reson=md::resonator_defaults;
        unsigned index=0;
        int last_pan=64;
        bool started=false;
        unsigned owner=tracks,silence=0; // samples since the chain went quiet
        void advance(unsigned n){sweep.tick(n);pan.tick(n);}
        // Before the first note. Reading the LFOs applies the ticks now; left
        // to pile up, they would all be worked through in the first note's block.
        void wait(unsigned n){advance(n);sweep.last();pan.last();}

        void tempo(unsigned bpm){
            auto a=md::lfo_defaults,b=a;
            a[4]=1;a[7]=78;b[0]=70;b[7]=86;
            sweep.controls(a,bpm);pan.controls(b,bpm);
        }
        void init(unsigned i,unsigned bpm){
            index=i;
            if(i==3||i==7){reson[0]=i==3?4:1;reson[3]=32;}
            filter.controls(preset,reson);
            filter.reset(); // Calculate resonance tables before audio starts.
            // Mild rate and bit reduction on percussion, clean transients on kicks.
            const bool percussion=i%4==2;
            // Use the lighter oversampled drive curves for the two toms and snares.
            constexpr int types[]={0,0,1,3,3,0,1,0};
            insert.controls(md::FxValues{{percussion?12:0,18,64,0,0,percussion?57:68,types[i],percussion?25:0}});
            tempo(bpm);
        }
        void begin(unsigned track){
            owner=track;
            if(started)filter.reset();
            started=false;silence=0;
            insert.reset();last_pan=64;
            sweep.reset(2*index+1);pan.reset(2*index+2);
        }
        void modulate(unsigned n,bool hit,bool control){ // then run `filter` over the same n samples
            sweep.tick();pan.tick();
            if(hit){filter.trigger(60);sweep.trigger();pan.trigger();}
            if(control||hit){
                auto f=preset;
                f[0]=std::clamp(f[0]+int(std::lround(sweep.last())),0,127);
                filter.controls(f,reson);
                last_pan=std::clamp(64+int(std::lround(pan.last())),0,127);
            }
            advance(n-1);
        }
    };
    Chain fx_[fx_tracks];
    md::MasterProcessor master_;
    bool wet_=false;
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
