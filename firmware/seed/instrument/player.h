// SPDX-License-Identifier: MIT
#pragma once
// Plays the pattern of the instrument: any machine on each of the sixteen tracks, through SRR, BITS, DRIVE, BIAS,
// TONE and TYPE of its FX page, the default AMP page
// and the shared delay and reverb. No hardware access: the same class runs in the desktop test.
#include "../audio-test/audio_test.h" // BenchSends: shared delay and reverb
#include "machine_mix.h"
#include "voice_pool.h"
#include "core/mix_fx.h"
#include "core/trigger_params.h"

class InstrumentPlayer {
public:
    static constexpr unsigned tracks=SoundGrid::tracks,block=64;
    SoundGrid own;
    explicit InstrumentPlayer(SoundGrid::Slow& slow):own(slow){}
    // Request from the main loop, applied at the next block.
    struct Request { bool play=false; std::uint8_t volume=5; std::uint16_t bpm=120; };
    void request(Request r){wanted_.store(std::uint32_t(r.play)|std::uint32_t(r.volume)<<8|std::uint32_t(r.bpm)<<16,std::memory_order_relaxed);}
    // Counts played steps of the pattern as a whole; the low six bits are the step now sounding.
    std::uint32_t steps_played() const {return played_.load(std::memory_order_relaxed);}
    // Where every track is: its step in the low six bits, above that two that change with every step.
    struct Playhead { std::uint8_t step=0,track[tracks]{}; };
    Playhead playhead() const {
        Playhead p;p.step=std::uint8_t(steps_played()&63);
        for(unsigned t=0;t<tracks;++t)p.track[t]=std::uint8_t(track_step_[t>>2].load(std::memory_order_relaxed)>>8*(t&3));
        return p;
    }
    unsigned hits() const {return hits_;}
    int sounding(unsigned track) const {return tracks_[track].voice?tracks_[track].voice->id:-1;}   // for tests

    void init(float* delay_memory,float* reverb_memory){
        sends_.attach(delay_memory,reverb_memory);
        sends_.controls(md::delay_defaults,md::reverb_defaults,int(bpm_));
        for(auto& k:tracks_)k.amp.controls(md::amp_defaults,int(bpm_));
    }
    void render(float* left,float* right,unsigned frames){
        apply();
        if(!playing_)own.turn();
        Now now[tracks];
        if(playing_)steps(frames,now);
        float dry[block]{},dsend[block]{},rsend[block]{},x[block];
        const unsigned side=own.live.load(std::memory_order_relaxed);
        const auto& sounds=own.sounds[side];const auto& locks=own.locks[side];
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            // A preset lock can bring another machine for one hit; it sounds on until the next.
            Voice* const usual=sounds.voice[t].load(std::memory_order_acquire);
            const bool hit=now[t].at>=0;
            Voice* const voice=hit?own.at(side,t,now[t].step):k.voice&&k.voice!=usual&&own.guest(side,t,k.voice)?k.voice:usual;
            const auto mix=[&](const Voice& v){
                const auto& m=machine_mix[v.id];
                for(unsigned i=0;i<frames;++i){const float y=x[i];dry[i]+=y*m.level;dsend[i]+=y*m.delay;rsend[i]+=y*m.reverb;}
            };
            if(voice!=k.voice){          // another machine: the old one fades out in this block
                if(k.voice&&!k.amp.idle()){
                    sound(k,x,frames);k.insert.process(x,frames);
                    k.amp.process(x,frames);
                    for(unsigned i=0;i<frames;++i)x[i]*=1-float(i+1)/float(frames);
                    mix(*k.voice);
                }
                k.voice=voice;k.amp.reset();k.insert.reset();k.gate=0;k.age=0;k.base[0]=k.base[1]=~0u;
            }
            if(!voice)continue;
            voice->machine->external_note(tracks_[(t+tracks-1)%tracks].note);
            if(!hit&&!k.locked)set_fx(k,sounds.fx[t],nullptr);
            const std::uint32_t base[2]={sounds.source[t][0].load(std::memory_order_relaxed),sounds.source[t][1].load(std::memory_order_relaxed)};
            md::Controls controls;std::memcpy(controls.data(),base,8);
            if(voice==usual&&(base[0]!=k.base[0]||base[1]!=k.base[1])){k.base[0]=base[0];k.base[1]=base[1];voice->machine->set_base(controls);}
            const unsigned at=hit?unsigned(now[t].at):frames;
            sound(k,x,at);
            if(hit){
                md::Hit h;h.trigger.velocity=now[t].velocity;h.trigger.note=now[t].note;h.trigger.gate_samples=k.gate=now[t].gate;k.note=now[t].note;
                // An MD voice glides to its controls. One that was only just set up gets them all with the hit.
                std::uint8_t lock[8];
                for(int i=0;i<2;++i){const std::uint32_t w=locks.source[t][now[t].step][i].load(std::memory_order_relaxed);std::memcpy(lock+4*i,&w,4);}
                if(voice!=usual){for(int c=0;c<8;++c)controls[c]=std::min<std::uint8_t>(lock[c],127);voice->machine->set_base(controls);}
                for(int c=0;c<8;++c)if(lock[c]<128||k.age<settled){h.lock_mask|=std::uint8_t(1<<c);h.locks[c]=lock[c]<128?lock[c]:controls[c];}
                voice->machine->note_on(h,controls);++hits_;
                sound(k,x+at,frames-at);
            }
            if(k.age<settled)k.age+=frames;
            if(!hit&&k.amp.idle())continue;   // adds exact zero
            k.insert.process(x,at);k.amp.process(x,at);
            if(hit){set_fx(k,sounds.fx[t],locks.fx[t][now[t].step]);k.insert.process(x+at,frames-at);k.amp.trigger(now[t].gate);k.amp.process(x+at,frames-at);}
            mix(*voice);
        }
        for(unsigned i=0;i<frames;++i){
            float dl,dr,rl,rr;
            sends_.process(dsend[i],dsend[i],rsend[i],rsend[i],dl,dr,rl,rr);
            gain_+=.002f*(target_-gain_);
            left[i]=limit((dry[i]+dl+rl)*gain_);right[i]=limit((dry[i]+dr+rr)*gain_);
        }
        frame_+=frames;
        own.blocks.fetch_add(1,std::memory_order_release);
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
    // The hit of a track in this block, if any.
    struct Now { int at=-1; std::uint8_t velocity=0,note=60,step=0; unsigned gate=1; };
    // The hits a step still has to give: one, or as many as its retrigger asks for.
    struct Train { double at=0; float period=0; std::uint32_t gate=1,last=1; std::uint8_t left=0,note=60,step=0; bool fresh=false; };
    static constexpr unsigned trains=8;             // per track; with more, the oldest stops
    Train trains_[tracks][trains];
    int early_[tracks]{};                           // the step that got its hits ahead of time, -1 = none
    std::uint32_t random_=1;
    void forget(){for(auto& t:trains_)for(auto& n:t)n.left=0;std::fill_n(early_,tracks,-1);}
    // The TRIGGER page as a step has it.
    void trigger_page(unsigned t,unsigned step,std::uint8_t (&v)[8]) const {
        const unsigned side=own.live.load(std::memory_order_relaxed);std::uint8_t l[8];
        for(int i=0;i<2;++i){
            const std::uint32_t b=own.sounds[side].trigger[t][i].load(std::memory_order_relaxed),w=own.locks[side].trigger[t][step][i].load(std::memory_order_relaxed);
            std::memcpy(v+4*i,&b,4);std::memcpy(l+4*i,&w,4);
        }
        for(int c=0;c<8;++c)if(l[c]<128)v[c]=l[c];
    }
    // As Instrument::schedule_step, but a chance is taken once for the step and not for each of its retriggers.
    void launch(unsigned t,unsigned step,double at,int cycle,const std::uint8_t (&v)[8]){
        const int gate=md::eidx(v[7],4),cond=md::eidx(v[3],md::cond_count);
        if(gate==3)return;                          // REST
        const bool fill=own.fill.load(std::memory_order_relaxed);
        if(cond>=1&&cond<=4){
            random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;
            if(int(std::uint64_t(random_)*100>>32)>=md::cond_percent[cond])return;
        }else if(cond>=5&&cond<=13){if(cycle%md::cond_loop[cond-5][1]!=md::cond_loop[cond-5][0]-1)return;}
        else if((cond==14&&!fill)||(cond==15&&fill)||(cond==16&&cycle)||(cond==17&&!cycle))return;
        const unsigned whole=step_length(t);
        const double length=whole,held=v[2]==md::trigger_defaults[2]?length:length*md::len_steps(v[2]),period=length*md::rate_sixths[md::eidx(v[5],8)]/6;
        const int pulses=gate==0?1:md::pulses_of(v[4]);
        Train n;n.at=std::max(at+length*(int(v[6])-64)/128,double(frame_));n.period=float(period);n.left=std::uint8_t(gate==2?1:pulses);n.note=v[0];n.step=std::uint8_t(step);n.fresh=true;
        const auto samples=[](double x){return std::uint32_t(std::max(1.,std::floor(x+.5)));};
        n.last=samples(gate==2?held+(pulses-1)*period:held);n.gate=samples(std::min(held,period));
        Train* to=&trains_[t][0];
        for(auto& x:trains_[t]){if(!x.left){to=&x;break;}if(x.at<to->at)to=&x;}
        *to=n;
    }
    // The steps that start in this block. Apart from the rest, for the board's memory: instrument.lds has no room for it in ITCM.
#ifdef __arm__
    [[gnu::noinline,gnu::flatten,gnu::section(".axi_code.steps")]]
#endif
    void steps(unsigned frames,Now (&now)[tracks]){
        const double length=44100.*60/bpm_/4;
        if(own.sounds[own.live.load(std::memory_order_relaxed)].timing.read(timing_,seen_)||retimed_){retimed_=false;due_=clock_.due(length,timing_);}
        while(playing_&&due_<double(frame_+frames)){
            if(clock_.change_point(timing_)&&own.turn()){          // another pattern starts here, at its own length and speed
                const double at=clock_.time(0,length,timing_,true);
                own.sounds[own.live.load(std::memory_order_relaxed)].timing.read(timing_,seen_);
                clock_.start(at);forget();                         // retriggers of the old one stop: their sounds and locks are gone
            }
            const unsigned lanes=clock_.arrive(length,timing_);
            for(unsigned t=0;t<tracks;++t)if(lanes>>t&1){
                const unsigned step=unsigned(clock_.step(int(t)));
                std::uint8_t v[8];
                if(early_[t]!=int(step)&&own.hit(t,step)){trigger_page(t,step,v);launch(t,step,due_,clock_.cycle(int(t)),v);}
                early_[t]=-1;
                // A step that comes before its place in the grid gets its hits one step ahead, unless another pattern may start first.
                const auto next=clock_.next(int(t),timing_);
                if(own.hit(t,unsigned(next.step))&&!(next.change&&own.queued.load(std::memory_order_relaxed))){
                    trigger_page(t,unsigned(next.step),v);
                    if(v[6]<64){launch(t,unsigned(next.step),clock_.time(next.ticks,length,timing_,next.wraps),next.cycle,v);early_[t]=next.step;}
                }
                auto& word=track_step_[t>>2];const unsigned shift=8*(t&3);const std::uint32_t old=word.load(std::memory_order_relaxed);
                word.store((old&~(255u<<shift))|((((old>>shift)+64)&192u)|step)<<shift,std::memory_order_relaxed);
            }
            if(lanes>>md::StepClock::master&1)played_.store(count_++<<6|unsigned(clock_.step(md::StepClock::master)),std::memory_order_relaxed);
            clock_.advance(length);due_=clock_.due(length,timing_);
        }
        // One hit for each track: of several within this block a step goes before a retrigger, and else the last one counts.
        const double end=double(frame_+frames);
        for(unsigned t=0;t<tracks;++t){
            const Train* best=nullptr;double best_at=0;bool best_fresh=false;unsigned gate=1;
            for(auto& n:trains_[t])while(n.left&&n.at<end){
                const bool fresh=n.fresh;const double at=n.at;
                if(!best||fresh>best_fresh||(fresh==best_fresh&&at>=best_at)){best=&n;best_at=at;best_fresh=fresh;gate=n.left==1?n.last:n.gate;}
                n.fresh=false;n.at+=n.period;--n.left;
            }
            if(!best)continue;
            if(const int v=own.hit(t,best->step)){          // muted or cleared meanwhile: silent
                now[t].at=int(std::max<std::uint64_t>(std::uint64_t(best_at),frame_)-frame_);
                now[t].velocity=std::uint8_t(v);now[t].note=best->note;now[t].step=best->step;now[t].gate=gate;
            }
        }
    }
    struct Track {
        Voice* voice=nullptr;
        unsigned gate=0;            // samples until the note is let go
        std::uint8_t note=60;       // the last one
        unsigned age=0;             // samples since this voice came, up to `settled`
        std::uint32_t base[2]{};    // what the voice was given
        md::Amp amp;
        md::TrackInsert insert;
        std::uint32_t fx[2]={~0u,~0u};   // the FX page the insert has
        bool locked=false;          // from the last step, until the next hit
    } tracks_[tracks];
    static constexpr unsigned settled=8192;
    unsigned step_length(unsigned t) const {return unsigned(44100.*60/bpm_/4*md::StepClock::ticks_of(int(t),timing_)/md::ticks_per_step);}
    // The FX page of the track, with the locks of a step on top.
    static void set_fx(Track& k,const std::atomic<std::uint32_t> (&base)[2],const std::atomic<std::uint32_t>* lock){
        std::uint8_t v[8],l[8];
        for(int i=0;i<2;++i){
            const std::uint32_t b=base[i].load(std::memory_order_relaxed),w=lock?lock[i].load(std::memory_order_relaxed):~0u;
            std::memcpy(v+4*i,&b,4);std::memcpy(l+4*i,&w,4);
        }
        k.locked=false;
        for(int c=0;c<8;++c)if(l[c]<128){v[c]=l[c];k.locked=true;}
        std::uint32_t now[2];std::memcpy(now,v,8);
        if(now[0]==k.fx[0]&&now[1]==k.fx[1])return;
        k.fx[0]=now[0];k.fx[1]=now[1];
        md::FxValues f;for(int c=0;c<8;++c)f[c]=v[c];
        k.insert.controls(f);
    }
    static void sound(Track& k,float* x,unsigned n){
        while(n){
            const unsigned m=k.gate?std::min(k.gate,n):n;
            k.voice->machine->render(x,m);
            x+=m;n-=m;
            if(k.gate&&!(k.gate-=m))k.voice->machine->note_off();
        }
    }
    inline static constexpr float volumes[11]={0,.03f,.05f,.08f,.12f,.18f,.25f,.35f,.48f,.62f,.8f};
    static float limit(float x){ // straight up to 0.7, then bends towards 1
        const float a=std::fabs(x);
        if(a<=.7f)return x;
        const float y=1-.09f/(a-.4f);
        return x<0?-y:y;
    }
    void apply(){
        if(own.restart.exchange(false,std::memory_order_acq_rel)&&playing_)start();
        const std::uint32_t w=wanted_.load(std::memory_order_relaxed);
        if(w==applied_)return;
        applied_=w;
        target_=volumes[std::min(w>>8&255,std::uint32_t(10))];
        const unsigned bpm=std::clamp<unsigned>(w>>16,30,300);
        if(bpm!=bpm_){bpm_=bpm;retimed_=true;sends_.tempo(md::delay_defaults,int(bpm));}
        const bool play=w&1;
        if(play&&!playing_)start();   // a stop keeps the tails
        if(!play)forget();
        playing_=play;
    }
    // From the first step; a pattern that waits for it starts now.
    void start(){own.turn();forget();clock_.start(double(frame_));retimed_=true;}
    BenchSends sends_;
    md::StepClock clock_;
    md::Timing timing_=md::default_timing();
    std::uint32_t seen_[10]{};
    std::atomic<std::uint32_t> track_step_[tracks/4]{};
    std::atomic<std::uint32_t> wanted_{0},played_{0};
    std::uint32_t applied_=0,count_=1;
    unsigned bpm_=128,hits_=0;
    bool playing_=false,retimed_=false;
    std::uint64_t frame_=0;
    double due_=0;
    float gain_=0,target_=0;
    float out_[2][block]{},previous_[2]{},current_[2]{};
    unsigned out_pos_=block,phase_=0;
};
