// SPDX-License-Identifier: MIT
#pragma once
// Plays the pattern of the instrument: any machine on each of the sixteen tracks, through its RESONATOR, FILTER, FX and
// AMP pages with two LFOs, then the mixer, the shared delay and reverb and the master. A stage at its neutral setting is left out. No hardware access: the same class runs in the desktop test.
#include "../audio-test/audio_test.h" // BenchSends: shared delay and reverb
#include "machine_mix.h"
#include "voice_pool.h"
#include "core/mix_fx.h"
#include "core/trigger_params.h"

// Code that has no room in ITCM and runs from the main RAM, see instrument.lds.
#ifdef __arm__
#define ELECTRUM_AXI(name) [[gnu::noinline,gnu::flatten,gnu::section(name)]]
#else
#define ELECTRUM_AXI(name)
#endif

class InstrumentPlayer {
public:
    using Sends=FixedSends<176401,11026>;        // TIME up to four beats at 30 BPM: 128 at 60 and up, less below that
    static constexpr unsigned tracks=SoundGrid::tracks,block=64;
    SoundGrid own;
    InstrumentPlayer(SoundGrid::Slow& slow,SoundGrid::Fast& fast):own(slow,fast){for(unsigned t=0;t<tracks;++t)tracks_[t].filter=new(fast.filter[t]) md::TrackFx(slow.line[t]);punch_.attach(slow.punch);}
    // Request from the main loop, applied at the next block.
    struct Request { bool play=false; std::uint8_t volume=5; std::uint16_t bpm=120; std::uint8_t part=0; };   // volume 0..10, part: hundredths on top
    void request(Request r){wanted_.store(std::uint32_t(r.play)|std::uint32_t(r.part&127)<<1|std::uint32_t(r.volume)<<8|std::uint32_t(r.bpm)<<16,std::memory_order_relaxed);}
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
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];k.amp.controls(md::amp_defaults,int(bpm_));
            for(unsigned l=0;l<2;++l)k.lfo[l].reset(t*2+l+1);
        }
    }
    // After each callback: the share of its time that it took. When that comes too close to all of it the player leaves stages out, the
    // filters and resonators first and then whole tracks, both from track 16 down: a late block is a click, and the buttons have to go on
    // working. It looks at four blocks at a time (5 ms) and leaves out more at once the further they are over.
    // They come back one by one, a second apart while there is room on average; one that was too much has to wait twice as long each time.
    void spent(float share){
        spent_+=share;most_=std::max(most_,share);
        if(++looked_<4)return;
        const float mean=spent_/4,most=most_;
        spent_=most_=0;looked_=0;++calm_;
        usual_+=(mean-usual_)*(1/64.f);
        const unsigned over=mean>.87f?unsigned(std::min(4.f,1+(mean-.87f)*(1/.05f))):most>1?1:0;
        if(!playing_)patience_=second;
        if(over){
            if(returned_&&calm_<2*second)patience_=std::min(patience_*2,32*second);
            returned_=false;relief_=std::min(2*tracks,relief_+over);calm_=0;
        }else if(relief_&&(playing_?calm_>patience_&&usual_<.74f:calm_>2&&mean<.7f)){--relief_;calm_=0;returned_=true;}
    }
    unsigned relief() const {return relief_;}    // 0: nothing is left out
    void render(float* left,float* right,unsigned frames){
        apply();
        if(!playing_)own.turn();
        punched_=own.punch.load(std::memory_order_relaxed);
        Now now[tracks];
        if(playing_){steps(frames,now);if(const unsigned keys=own.played.exchange(0,std::memory_order_acquire))play(keys,now);strike(frames,now);}
        Bus bus{};
        float x[block];
        const unsigned side=own.live.load(std::memory_order_relaxed);
        const auto& sounds=own.sounds[side];const auto& locks=own.locks[side];
        const std::uint32_t version=sounds.version.load(std::memory_order_acquire)<<1|side;
        if(version!=version_||shared_step_!=shared_seen_)shared(side);
        const bool changed=version!=version_||retuned_;version_=version;retuned_=false;
        for(unsigned t=0;t<tracks;++t){
            Track& k=tracks_[t];
            // A preset lock can bring another machine for one hit; it sounds on until the next.
            Voice* const usual=sounds.voice[t].load(std::memory_order_acquire);
            if(t+relief_>=2*tracks){     // too much to do: this track makes no sound and, just as important, takes no time
                if(k.voice&&!k.amp.idle())leave(bus,k,t,x,frames);
                k.voice=nullptr;k.amp.reset();k.gate=0;continue;
            }
            const bool hit=now[t].at>=0,plain=now[t].step==no_step;
            Voice* const voice=hit&&plain?usual:hit?own.at(side,t,now[t].step):k.voice&&k.voice!=usual&&own.guest(side,t,k.voice)?k.voice:usual;
            if(voice!=k.voice){          // another machine: the old one fades out in this block
                if(k.voice&&!k.amp.idle())leave(bus,k,t,x,frames);
                k.speed=whole;k.voice=voice;k.amp.reset();k.insert.reset();k.gate=0;k.age=0;k.base[0]=k.base[1]=~0u;k.fine={};
            }
            if(!voice)continue;
            voice->machine->external_note(tracks_[(t+tracks-1)%tracks].note);
            if(!hit&&changed&&!k.locked)pages(k,t,side,-1);
            const std::uint32_t base[2]={sounds.source[t][0].load(std::memory_order_relaxed),sounds.source[t][1].load(std::memory_order_relaxed)};
            const std::uint32_t cents[2]={sounds.fine[t][0].load(std::memory_order_relaxed),sounds.fine[t][1].load(std::memory_order_relaxed)};
            md::Controls controls,fine;std::memcpy(controls.data(),base,8);std::memcpy(fine.data(),cents,8);
            if(voice==usual&&(base[0]!=k.base[0]||base[1]!=k.base[1]||cents[0]!=k.cents[0]||cents[1]!=k.cents[1])){
                k.base[0]=base[0];k.base[1]=base[1];k.cents[0]=cents[0];k.cents[1]=cents[1];k.sounding=controls;k.fine=fine;voice->machine->set_fine(fine);voice->machine->set_base(controls);
            }
            else if(k.moving&&!hit)move_source(k);
            const unsigned at=hit?unsigned(now[t].at):frames;
            speed(k,k.tune);
            sound(k,x,at);
            if(hit){
                k.tune=now[t].tune;speed(k,k.tune);k.pluck=1;
                md::Hit h;h.trigger.velocity=now[t].velocity;h.trigger.note=now[t].note;h.trigger.gate_samples=k.gate=k.speed==whole?now[t].gate:std::max(1u,unsigned(std::uint64_t(now[t].gate)*k.speed>>16));k.note=now[t].note;
                // An MD voice glides to its controls. One that was only just set up gets them all with the hit.
                std::uint8_t lock[8];
                for(int i=0;i<2;++i){const std::uint32_t w=plain?~0u:locks.source[t][now[t].step][i].load(std::memory_order_relaxed);std::memcpy(lock+4*i,&w,4);}
                if(voice!=usual){for(int c=0;c<8;++c)controls[c]=std::min<std::uint8_t>(lock[c],127);voice->machine->set_base(controls);}
                k.sounding=controls;k.fine=voice==usual?fine:md::Controls{};
                std::uint8_t part[8]{};
                if(!plain&&locks.fine[t][now[t].step].load(std::memory_order_relaxed)&128)for(int i=0;i<2;++i){const std::uint32_t w=locks.source_fine[t][now[t].step][i].load(std::memory_order_relaxed);std::memcpy(part+4*i,&w,4);}
                for(int c=0;c<8;++c)if(lock[c]<128)k.fine[c]=part[c];
                for(int c=0;c<8;++c)if(lock[c]<128||k.age<settled){h.lock_mask|=std::uint8_t(1<<c);k.sounding[c]=h.locks[c]=lock[c]<128?lock[c]:controls[c];}
                if(const int c=decay_control(voice->id);c>=0&&(punched_&P::bit(P::DecLong))){h.lock_mask|=std::uint8_t(1<<c);k.sounding[c]=h.locks[c]=std::uint8_t(std::min(127,k.sounding[c]+40));k.fine[c]=0;}
                voice->machine->set_fine(k.fine);
                voice->machine->note_on(h,controls);++hits_;
                sound(k,x+at,frames-at);
            }
            if(k.age<settled)k.age+=frames;
            if(!hit&&k.amp.idle()){if(k.lfos)for(auto& l:k.lfo)l.tick(frames);continue;}   // adds exact zero
            stages(k,t,x,at);mix(bus,k,t,x,0,at);
            if(hit){
                pages(k,t,side,plain?-1:int(now[t].step));
                for(auto& l:k.lfo)l.trigger();
                if(k.filtered)k.filter->trigger(k.note);
                k.amp.trigger(now[t].gate);
                stages(k,t,x+at,frames-at);mix(bus,k,t,x+at,at,frames-at);
            }
        }
        for(unsigned i=0;i<frames;++i){
            float dl,dr,rl,rr;
            sends_.process(bus.delay[0][i],bus.delay[1][i],bus.reverb[0][i],bus.reverb[1][i],dl,dr,rl,rr);
            left[i]=bus.dry[0][i]+dl+rl;right[i]=bus.dry[1][i]+dr+rr;
        }
        if(mastered_)finish(left,right,bus.key,frames);
        punch(left,right,frames);
        for(unsigned i=0;i<frames;++i){
            gain_+=.002f*(target_-gain_);
            left[i]=limit(left[i]*gain_);right[i]=limit(right[i]*gain_);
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
    struct Now { int at=-1; std::uint8_t velocity=0,note=60,step=0; std::int8_t tune=0; unsigned gate=1; };
    static constexpr std::uint8_t no_step=255;      // a hit from a key, without the locks of a step
    // LIVE RECORDING: the keys sound at once, and the main loop is told on which step and how far from it that was. So a take
    // plays back when it was heard.
    ELECTRUM_AXI(".axi_code.play")
    void play(unsigned keys,Now (&now)[tracks]){
        const unsigned side=own.live.load(std::memory_order_relaxed);
        for(unsigned t=0;t<tracks;++t)if(keys>>t&1){
            std::uint8_t v[8];
            for(int i=0;i<2;++i){const std::uint32_t b=own.sounds[side].trigger[t][i].load(std::memory_order_relaxed);std::memcpy(v+4*i,&b,4);}
            const double whole=step_length(t),length=v[2]==md::trigger_defaults[2]?whole:whole*md::len_steps(v[2]);
            now[t]={0,std::max<std::uint8_t>(v[1],1),v[0],no_step,0,unsigned(std::max(1.,length+.5))};
            int step=clock_.step(int(t));if(step<0)continue;
            const auto next=clock_.next(int(t),timing_);
            const double here=double(frame_),last=began_[t],coming=clock_.time(next.ticks,44100.*60/bpm_/4,timing_,next.wraps);
            double off=here-last;
            // Nearer to the coming step, unless that may belong to another pattern.
            if(off>coming-here&&!(next.change&&own.queued.load(std::memory_order_relaxed))){
                off=here-coming;step=next.step;
                if(!own.hit(t,unsigned(step)))early_[t]=step;           // it has sounded: not again when the step comes
            }
            const int micro=std::clamp(int(std::lround(off/whole*128))+64,0,127);
            const std::uint32_t n=own.taken.load(std::memory_order_relaxed);
            own.take[n%SoundGrid::take_count].store(t|unsigned(step)<<8|unsigned(micro)<<16|side<<24,std::memory_order_relaxed);
            own.taken.store(n+1,std::memory_order_release);
        }
    }
    double began_[tracks]{};                        // when the step each track is on began
    using P=md::PunchFx;
    // The hits that sounded last together, for STUTTER and ARP.
    struct Struck { std::uint8_t velocity,note,step; } struck_[tracks]{};
    unsigned struck_mask_=0,strikes_=0;
    double struck_at_=0,strike_=0,line_=0;          // line_: a sixteenth without swing
    bool striking_=false;
    double sixteenth() const {return 44100.*60/bpm_/4;}
    // While STUTTER is held those hits come again and the pattern waits; ARP gives them one at a time, up and down in fifths and octaves.
    ELECTRUM_AXI(".axi_code.strike")
    void strike(unsigned frames,Now (&now)[tracks]){
        const bool arp=punched_&P::bit(P::Arp),short_=punched_&P::bit(P::Stutter16),on=arp||short_||(punched_&P::bit(P::Stutter8));
        if(!on||!struck_mask_){
            for(unsigned t=0;t<tracks;++t)if(now[t].at>=0){
                const double at=double(frame_)+now[t].at;
                if(at-struck_at_>sixteenth()/2){struck_mask_=0;struck_at_=at;}
                struck_mask_|=1u<<t;struck_[t]={now[t].velocity,now[t].note,now[t].step};
            }
            striking_=false;return;
        }
        const double length=arp||short_?sixteenth():2*sixteenth(),here=double(frame_);
        if(!striking_||length!=strike_length_){         // from the next line of the grid, or at once just after one
            const double last=line_+std::floor((here-line_)/length)*length;
            strike_=here-last<.2*length&&here-struck_at_>.5*length?here:last+length;      // not when they only just sounded: that would be a flam
            if(!striking_)strikes_=0;
            striking_=true;strike_length_=length;
        }
        for(auto& n:now)n.at=-1;
        if(strike_>=here+frames)return;
        const int at=int(std::max(0.,strike_-here));
        static constexpr std::int8_t climb[8]={0,7,12,7,0,-5,-12,-5};
        unsigned count=0;for(unsigned t=0;t<tracks;++t)count+=struck_mask_>>t&1;
        unsigned nth=0;
        for(unsigned t=0;t<tracks;++t)if(struck_mask_>>t&1){
            if(arp&&nth++!=strikes_%count)continue;
            if(struck_[t].step!=no_step&&!own.hit(t,struck_[t].step))continue;       // muted or cleared meanwhile
            now[t]={at,struck_[t].velocity,struck_[t].note,struck_[t].step,arp?climb[strikes_%8]:std::int8_t(0),std::max(1u,unsigned(length/2))};
        }
        ++strikes_;
        const double line=line_+std::floor((strike_-line_)/length+.5)*length;     // back on the grid after a first one that came late
        strike_=line+length;
    }
    double strike_length_=0;
    // The control of a machine that makes it ring longer, or -1.
    static constexpr int decay_control(int id){return id==2||id==6||(id>=31&&id<=41)?-1:id==42?5:id==43||id==53?2:1;}
    ELECTRUM_AXI(".axi_code.punch")
    void punch(float* left,float* right,unsigned n){punch_.process(left,right,n,punched_,line_,sixteenth(),double(frame_));}
    // The hits a step still has to give: one, or as many as its retrigger asks for.
    struct Train { double at=0; float period=0; std::uint32_t gate=1,last=1; std::uint8_t left=0,note=60,step=0; bool fresh=false; };
    static constexpr unsigned trains=8;             // per track; with more, the oldest stops
    Train trains_[tracks][trains];
    int early_[tracks]{};                           // the step that got its hits ahead of time, -1 = none
    std::uint32_t random_=1;
    void forget(){struck_mask_=0;for(auto& t:trains_)for(auto& n:t)n.left=0;std::fill_n(early_,tracks,-1);}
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
    ELECTRUM_AXI(".axi_code.steps")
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
                const unsigned step=unsigned(clock_.step(int(t)));began_[t]=due_;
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
            if(lanes>>md::StepClock::master&1&&!(clock_.step(md::StepClock::master)&1))line_=due_;
            if(lanes>>md::StepClock::master&1){shared_step_=clock_.step(md::StepClock::master);played_.store(count_++<<6|unsigned(shared_step_),std::memory_order_relaxed);}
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
    struct Bus { float dry[2][block],delay[2][block],reverb[2][block],key[block]; };   // key: the track the compressor listens to
    static constexpr unsigned page_count=SoundGrid::pages;
    enum { Filter,Resonator,AmpPage,Fx,Lfo1,Lfo2,Level };
    using Values=std::array<md::FxSound,page_count>;
    static Values defaults(){Values v;for(unsigned g=0;g<page_count;++g)v[g]=md::exact(md::track_defaults[g]);return v;}
    static constexpr std::uint32_t whole=65536;
    struct Track {
        Voice* voice=nullptr;
        unsigned gate=0;            // samples until the note is let go
        std::uint8_t note=60;       // the last one
        bool locked=false;          // from the last step, until the next hit
        bool left_out=false;        // to save time
        bool lfos=false,moving=false;                // an LFO does something; the SOURCE page is moved by one
        bool filtered=false,filter_wanted=false;     // the filter and resonator run; their pages are not neutral
        std::uint8_t linger=0;      // blocks they go on after that
        std::int8_t tune=0;         // semitones from ARP, until the next hit
        std::uint32_t speed=whole,part=0;   // the voice runs slower or faster (65536 = as it is) and is read between two samples
        float before=0,after=0,pluck=1;     // those two samples; the short decay of DEC-
        unsigned age=0;             // samples since this voice came, up to `settled`
        int by[2]{};                // how far the LFOs moved their targets
        std::uint32_t base[2]{},cents[2]{};    // what the voice was given, and its hundredths
        md::Controls fine{};        // the hundredths that sound
        md::Controls sounding{},moved{};    // the same with the locks of the last hit, and with the LFOs
        Values value=defaults(),now=defaults();    // the pages with those locks, and with the LFOs too
        float level=1,delay=0,reverb=0;
        md::Lfo lfo[2];
        md::Amp amp;
        md::TrackInsert insert;
        md::TrackFx* filter=nullptr;
    } tracks_[tracks];
    static constexpr unsigned settled=8192;
    unsigned step_length(unsigned t) const {return unsigned(44100.*60/bpm_/4*md::StepClock::ticks_of(int(t),timing_)/md::ticks_per_step);}
    // The pages of the track, with the locks of a step on top.
    ELECTRUM_AXI(".axi_code.pages")
    void pages(Track& k,unsigned t,unsigned side,int step){
        const auto& base=own.sounds[side].page[t];
        const unsigned has=step>=0?own.locks[side].has[t][step].load(std::memory_order_relaxed):0;
        const unsigned fine=own.sounds[side].fine_pages[t].load(std::memory_order_relaxed),lock_fine=step>=0?own.locks[side].fine[t][step].load(std::memory_order_relaxed):0;
        k.locked=has!=0;
        for(unsigned g=0;g<page_count;++g){
            std::uint8_t v[8],l[8];
            for(int i=0;i<2;++i){
                const std::uint32_t b=base[g][i].load(std::memory_order_relaxed),w=has>>g&1?own.locks[side].page[t][step][g][i].load(std::memory_order_relaxed):~0u;
                std::memcpy(v+4*i,&b,4);std::memcpy(l+4*i,&w,4);
            }
            for(int c=0;c<8;++c)k.value[g][c]=float(std::clamp<int>(l[c]<128?l[c]:v[c],md::fx_min(int(g),c),md::fx_max(int(g),c)));
            if((fine|lock_fine)>>g&1){       // most often there are none
                std::uint8_t a[8]{},b[8]{};
                for(int i=0;i<2;++i){
                    if(fine>>g&1){const std::uint32_t w=own.sounds[side].page_fine[t][g][i].load(std::memory_order_relaxed);std::memcpy(a+4*i,&w,4);}
                    if(lock_fine>>g&1){const std::uint32_t w=own.locks[side].page_fine[t][step][g][i].load(std::memory_order_relaxed);std::memcpy(b+4*i,&w,4);}
                }
                for(int c=0;c<8;++c)k.value[g][c]=std::min(k.value[g][c]+float(l[c]<128?b[c]:a[c])*.01f,float(md::fx_max(int(g),c)));
            }
        }
        if(step>=0&&(punched_&P::bit(P::DecLong)))k.value[AmpPage][1]=std::min(127.f,k.value[AmpPage][1]+20);
        k.lfos=false;
        for(int l=0;l<2;++l){k.lfo[l].controls(k.value[Lfo1+l],int(bpm_));k.lfos|=k.value[Lfo1+l][3]!=0&&k.value[Lfo1+l][7]!=64;}
        apply(k,true);
    }
    // Where DEST of an LFO points, from 9 on: the filter, resonator and AMP pages, five values of the FX page, LEVEL, TONE and BITS.
    static constexpr int page_of(int to){return to<=32?(to-9)/8:to==38?int(Level):int(Fx);}
    static constexpr int control_of(int to){return to<=32?(to-9)%8:to<=37?to-33:to==38?0:to==39?5:7;}
    // Gives the stages what changed; with an LFO on, every sixteen samples.
    ELECTRUM_AXI(".axi_code.apply")
    void apply(Track& k,bool all){
        int by[2]{};
        if(k.lfos)for(int l=0;l<2;++l)if(k.value[Lfo1+l][3]!=0&&k.value[Lfo1+l][7]!=64)by[l]=int(__builtin_roundf(k.lfo[l].last()));     // whole steps: then the filter and the rest only work when one is crossed
        if(!all&&by[0]==k.by[0]&&by[1]==k.by[1]&&!k.moving)return;
        k.by[0]=by[0];k.by[1]=by[1];
        Values v=k.value;int source[8]{};bool moving=false;
        const auto add=[&](int g,int c,int n){v[std::size_t(g)][std::size_t(c)]+=float(n);};
        if(k.lfos)for(int l=0;l<2;++l){
            const int to=int(k.value[Lfo1+l][3]);if(!to||k.value[Lfo1+l][7]==64)continue;
            if(to<=8){source[to-1]+=by[l];moving=true;}
            else add(page_of(to),control_of(to),by[l]);
        }
        if(k.lfos)for(int l=0;l<2;++l)if(const int to=int(k.value[Lfo1+l][3]);to>8){     // the other values are within their range as they are
            const int g=page_of(to),c=control_of(to);float& x=v[std::size_t(g)][std::size_t(c)];
            x=std::clamp(x,float(md::fx_min(g,c)),float(md::fx_max(g,c)));
        }
        if(moving||k.moving){
            k.moving=moving;
            for(int c=0;c<8;++c)k.moved[c]=std::uint8_t(std::clamp(k.sounding[c]+source[c],0,127));
        }
        const bool filter=!md::same(v[Filter],k.now[Filter])||!md::same(v[Resonator],k.now[Resonator]);
        if(filter||all){
            k.filter_wanted=v[Resonator][0]!=0||v[Filter][0]!=0||v[Filter][1]!=127||v[Filter][6]!=64||v[Filter][7]!=0;
            if(k.filter_wanted&&!k.filtered&&!k.left_out){k.filtered=true;k.filter->controls(v[Filter],v[Resonator]);k.filter->reset();}
            if(k.filtered)k.filter->controls(v[Filter],v[Resonator]);
        }
        if(all||!md::same(v[AmpPage],k.now[AmpPage]))k.amp.controls(v[AmpPage],int(bpm_));
        if(!md::same(v[Fx],k.now[Fx]))k.insert.controls(v[Fx]);
        k.now=v;
        k.level=v[Level][0]/100.f;k.delay=v[Fx][3]*(1/127.f);k.reverb=v[Fx][4]*(1/127.f);
    }
    void move_source(Track& k){k.voice->machine->set_base(k.moved);if(!k.lfos)k.moving=false;}
    // All that follows the voice, up to the mixer.
    void stages(Track& k,unsigned t,float* x,unsigned n){
        if(k.pluck<1||(punched_&P::bit(P::DecShort)))pluck(k,x,n);
        k.left_out=t+relief_>=tracks;
        if(!k.lfos&&!k.filtered&&!k.filter_wanted){k.insert.process(x,n);k.amp.process(x,n);return;}
        wet(k,x,n);
    }
    ELECTRUM_AXI(".axi_code.pluck")
    void pluck(Track& k,float* x,unsigned n){
        const bool on=punched_&P::bit(P::DecShort);
        for(unsigned i=0;i<n;++i){x[i]*=k.pluck;k.pluck=on?k.pluck*.9994f:std::min(1.f,k.pluck+1/256.f);}     // 38 ms; all back when the key is let go
    }
    ELECTRUM_AXI(".axi_code.wet")
    void wet(Track& k,float* x,unsigned n){
        while(n){
            const unsigned m=k.lfos?std::min(n,16u):n;
            if(k.lfos){for(auto& l:k.lfo)l.tick(m);apply(k,false);}
            if(k.left_out)k.filtered=false;
            else if(k.filter_wanted){
                if(!k.filtered){k.filtered=true;k.filter->reset();k.filter->controls(k.now[Filter],k.now[Resonator]);}
                k.linger=8;
            }else if(k.filtered&&!--k.linger)k.filtered=false;   // a resonator that was switched off fades out first
            if(k.filtered)k.filter->process(x,m);
            k.insert.process(x,m);k.amp.process(x,m);
            x+=m;n-=m;
        }
    }
    void mix(Bus& bus,const Track& k,unsigned t,const float* x,unsigned from,unsigned n){
        const auto& m=machine_mix[k.voice->id];
        const float level=m.level*k.level,delay=k.level*(m.delay+m.level*k.delay),reverb=k.level*(m.reverb+m.level*k.reverb);
        for(int s=0;s<2;++s){
            const float pan=s?k.amp.right:k.amp.left;
            const float a=level*pan,b=delay*pan,c=reverb*pan;
            float *__restrict const dry=bus.dry[s]+from,*__restrict const d=bus.delay[s]+from,*__restrict const r=bus.reverb[s]+from;
            const float* __restrict const in=x;
            if(b==0&&c==0){
                _Pragma("GCC unroll 4") for(unsigned i=0;i<n;++i)dry[i]+=in[i]*a;
            }else{
                _Pragma("GCC unroll 4") for(unsigned i=0;i<n;++i){const float y=in[i];dry[i]+=y*a;d[i]+=y*b;r[i]+=y*c;}
            }
        }
        if(t+1==key_)for(unsigned i=0;i<n;++i)bus.key[from+i]=x[i]*level;
    }
    // The pages all tracks share, with the locks of the step of the pattern as a whole.
    ELECTRUM_AXI(".axi_code.shared")
    void shared(unsigned side){
        shared_seen_=shared_step_;
        std::array<md::FxSound,md::global_page_count> v;
        for(int g=0;g<md::global_page_count;++g){
            std::uint8_t b[8],l[8];
            for(int i=0;i<2;++i){
                const std::uint32_t w=own.sounds[side].master[g][i].load(std::memory_order_relaxed),o=shared_step_<0?~0u:own.locks[side].master[shared_step_][g][i].load(std::memory_order_relaxed);
                std::memcpy(b+4*i,&w,4);std::memcpy(l+4*i,&o,4);
            }
            std::uint8_t f[8],h[8]{};
            for(int i=0;i<2;++i){
                const std::uint32_t w=own.sounds[side].master_fine[g][i].load(std::memory_order_relaxed),o=shared_step_<0?0:own.locks[side].master_fine[shared_step_][g][i].load(std::memory_order_relaxed);
                std::memcpy(f+4*i,&w,4);std::memcpy(h+4*i,&o,4);
            }
            for(int c=0;c<8;++c){const bool lock=l[c]<128;const float most=float(md::master_max(g,c));v[g][c]=std::clamp(float(lock?l[c]:b[c])+float(lock?h[c]:f[c])*.01f,float(md::master_min(g,c)),most);}
        }
        if(!md::same(v[2],shared_[2])||!md::same(v[3],shared_[3]))sends_.controls(v[2],v[3],int(bpm_));
        if(!md::same(v[0],shared_[0])||!md::same(v[1],shared_[1]))master_.controls(v[0],v[1]);
        shared_=v;key_=unsigned(v[1][5]);
        const bool on=v[0][0]!=100||v[0][1]!=0||v[1][7]!=0;
        if(on&&!mastered_){master_.reset();master_.controls(v[0],v[1]);}
        mastered_=on;
    }
    ELECTRUM_AXI(".axi_code.finish")
    void finish(float* left,float* right,const float* key,unsigned n){
        const float volume=shared_[0][0]/100.f*5;          // the core drives its master with a fifth of the mix
        for(unsigned i=0;i<n;++i){
            float l=left[i]*.2f,r=right[i]*.2f;
            master_.process(l,r,key[i]*.2f,key_!=0);
            left[i]=l*volume;right[i]=r*volume;
        }
    }
    // The last block of a voice: it fades out.
    ELECTRUM_AXI(".axi_code.leave")
    void leave(Bus& bus,Track& k,unsigned t,float* x,unsigned frames){
        sound(k,x,frames);stages(k,t,x,frames);
        for(unsigned i=0;i<frames;++i)x[i]*=1-float(i+1)/float(frames);
        mix(bus,k,t,x,0,frames);
    }
    static void sound(Track& k,float* x,unsigned n){if(k.speed==whole)raw(k,x,n);else bent(k,x,n);}
    // An octave down is the voice at half its speed: lower and longer, for any machine.
    void speed(Track& k,int tune){
        const bool down=punched_&P::bit(P::OctDown);
        if(!tune&&!down){k.speed=whole;return;}
        if(k.speed==whole){k.part=0;k.before=k.after=0;}
        k.speed=std::uint32_t(std::lround(65536*std::exp2((tune-(down?12:0))/12.f)));
    }
    ELECTRUM_AXI(".axi_code.bent")
    static void bent(Track& k,float* x,unsigned n){
        float y[2*block+2];
        raw(k,y,unsigned((k.part+std::uint64_t(n)*k.speed)>>16));
        const float* from=y;
        for(unsigned i=0;i<n;++i){
            x[i]=k.before+(k.after-k.before)*(float(k.part)*(1/65536.f));
            for(k.part+=k.speed;k.part>=whole;k.part-=whole){k.before=k.after;k.after=*from++;}
        }
    }
    static void raw(Track& k,float* x,unsigned n){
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
    ELECTRUM_AXI(".axi_code.requests")
    void apply(){
        if(own.restart.exchange(false,std::memory_order_acq_rel)&&playing_)start();
        const std::uint32_t w=wanted_.load(std::memory_order_relaxed);
        if(w==applied_)return;
        applied_=w;
        const unsigned level=std::min(w>>8&255,std::uint32_t(10));
        target_=volumes[level]+(volumes[std::min(level+1,10u)]-volumes[level])*float(w>>1&127)*.01f;
        const unsigned bpm=std::clamp<unsigned>(w>>16,30,300);
        if(bpm!=bpm_){bpm_=bpm;retimed_=retuned_=true;sends_.tempo(shared_[2],int(bpm));for(auto& k:tracks_)for(int l=0;l<2;++l)k.lfo[l].controls(k.value[Lfo1+l],int(bpm));}
        const bool play=w&1;
        if(play&&!playing_)start();   // a stop keeps the tails
        if(!play)forget();
        playing_=play;
    }
    // From the first step; a pattern that waits for it starts now.
    void start(){own.turn();forget();clock_.start(double(frame_));retimed_=true;}
    Sends sends_;
    md::PunchFx punch_;
    unsigned punched_=0;
    md::MasterProcessor master_;
    std::array<md::FxSound,md::global_page_count> shared_{md::exact(md::master_page_defaults[0]),md::exact(md::master_page_defaults[1]),md::exact(md::master_page_defaults[2]),md::exact(md::master_page_defaults[3])};
    std::uint32_t version_=~0u;
    int shared_step_=-1,shared_seen_=-1;
    unsigned key_=0,relief_=0,looked_=0,calm_=0;
    static constexpr unsigned second=187;           // in fours of blocks
    unsigned patience_=second;bool returned_=false; // the last change was that something came back
    float spent_=0,most_=0,usual_=0;
    bool mastered_=false,retuned_=false;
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
