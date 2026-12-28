// SPDX-License-Identifier: MIT
#pragma once
#include "efm_bd.h"
#include "fm_stat.h"
#include "catalog.h"
#include "pattern.h"
#include "track_fx.h"
#include "amp.h"
#include "mix_fx.h"
#include "mono_synth.h"
#include "bohm_kick.h"
#include "tr808.h"
#include <array>
#include <atomic>
#include <algorithm>
#include <vector>
#include <memory>
#include <cmath>
#include <cstring>
namespace md {
constexpr int track_count = 16, step_count = pattern_steps;
enum class CommandKind { Play, Stop, SourceBase, ToggleStep, SourceLock, Mute, Tempo, TriggerBase, TriggerLock, AssignMachine, ToggleMuteMask, PatternTransfer, FxBase, FxLock, MasterBase, MasterLock, SetStep, Flag, AccentAmount, SlideValue, Fill, NameChar, FlagMask, Timing, ExtendPage, LiveHit, SourceFine, ResetValue, SourceFineLock, FxFine, FxFineLock, MasterFine, MasterFineLock };   // Mute, ToggleMuteMask: control 0 global, 1 pattern; FlagMask: control 0/1 ACCENT ALL/track, 2/3 SLIDE ALL/track, value = steps of the page that begins at step; Timing: control = TimingField; ExtendPage: page step becomes a copy of page control if it has no trigs, value 1 = on all tracks; NameChar: step = position (0..15), value = ASCII (0 ends the name)
struct Command { CommandKind kind; int track=0, step=0, control=0, value=0; };
struct StepSnapshot { std::int16_t sound; std::int8_t trig,unused,source_locks[8],trigger_locks[8],filter_locks[8],resonator_locks[8],amp_locks[8],extra_locks[4][8];
    std::int8_t source_lock_fine[8],page_lock_fine[track_page_count][8]; };   // sound: preset lock, a number the host gives; fine: hundredths on top of the locks, 0..99, the Seed only out; 0 = none
struct TrackSnapshot { int muted;   /* bit0 global (project), bit1 pattern */ int machine; int source_base[8]; std::int8_t source_fine[8],page_fine[track_page_count][8]; /* hundredths on top, 0..99; the Seed only */ int trigger_base[8]; int filter_base[8],resonator_base[8],amp_base[8]; int extra_base[4][8]; StepSnapshot steps[step_count]; };
struct InstrumentSnapshot { int playing, step, tempo; TrackSnapshot tracks[track_count]; int master_base[global_page_count][8]; std::int8_t master_locks[step_count][global_page_count][8],master_fine[global_page_count][8],master_lock_fine[step_count][global_page_count][8]; int pattern_name[33]; int accent_amount; std::uint64_t accent[18], slide[18]; int pattern, queued; Timing timing; int track_step[track_count]; };   // step: the shared pages, track_step: every track; pattern 0..127 playing now, queued -1 = none
static_assert(sizeof(InstrumentSnapshot) % sizeof(int) == 0 && sizeof(StepSnapshot) == 140);
inline void clear_step(StepSnapshot& s){std::memset(&s,-1,sizeof s);s.sound=0;s.trig=s.unused=0;std::memset(s.source_lock_fine,0,sizeof s.source_lock_fine+sizeof s.page_lock_fine);}

class Instrument {
private:
    std::array<std::vector<std::max_align_t>,track_count*machine_count> memory;
    std::array<std::unique_ptr<md::Machine>,track_count*machine_count> machine_pool;
    int assignments[track_count]{0,1,2};
    std::array<md::Machine*,track_count> voices;
    std::array<std::unique_ptr<md::Engine>,track_count> engines;
    md::Controls base[track_count];
    std::array<TrackFx,track_count> effects_;
    std::array<Amp,track_count> amps_;
    std::array<std::array<FxValues,track_page_count>,track_count> fx_base_{},fx_effective_{};
    std::array<std::array<std::array<Locks,track_page_count>,step_count>,track_count> fx_locks_{};
    std::array<TrackInsert,track_count> inserts_;
    std::array<std::array<Lfo,2>,track_count> lfos_;
    std::array<std::array<FxValues,track_page_count>,track_count> modulated_{};
    // Per-track mix factors from modulated_, refreshed by update_track.
    std::array<float,track_count> mix_level_{},mix_delay_{},mix_reverb_{};
    std::array<FxValues,global_page_count> master_base_=master_page_defaults,master_effective_=master_page_defaults;
    std::array<std::array<Locks,global_page_count>,step_count> master_locks_{};
    SendBus sends_;
    MasterProcessor master_;
    void update_track(int t){
        auto values=fx_effective_[t];std::array<int,8> source{};
        for(int l=0;l<2;++l){const auto& controls=values[4+l];int dest=controls[3];int offset=int(std::lround(lfos_[t][l].last()));
            if(dest>=1&&dest<=8)source[dest-1]+=offset;
            else if(dest>=9&&dest<=32){int p=(dest-9)/8,c=(dest-9)%8;values[p][c]+=offset;}
            else if(dest>=33&&dest<=37)values[3][dest-33]+=offset;
            else if(dest==38)values[6][0]+=offset;
            else if(dest==39)values[3][5]+=offset;
            else if(dest==40)values[3][7]+=offset;
        }
        for(int p=0;p<track_page_count;++p)for(int c=0;c<8;++c)if(glide_fx_[t][p][c].active){const auto& g=glide_fx_[t][p][c];double u=std::clamp((double(frame)-g.start)/(g.end-g.start),0.0,1.0);values[p][c]+=int(std::lround(g.delta*u));}
        for(int p=0;p<track_page_count;++p)for(int c=0;c<8;++c)values[p][c]=std::clamp(values[p][c],fx_min(p,c),fx_max(p,c));
        for(int c=0;c<8;++c)if(glide_[t][c].active){const auto& g=glide_[t][c];double u=std::clamp((double(frame)-g.start)/(g.end-g.start),0.0,1.0);source[c]+=int(std::lround(g.delta*u));}
        engines[t]->modulation(source);
        // Only pages that changed are re-derived (Amp and insert controls cost
        // several pow/exp calls each).
        if(values!=modulated_[t]){
            const auto& old=modulated_[t];
            if(values[0]!=old[0]||values[1]!=old[1])effects_[t].controls(values[0],values[1]);
            if(values[2]!=old[2])amps_[t].controls(values[2],tempo);
            if(values[3]!=old[3])inserts_[t].controls(values[3]);
            modulated_[t]=values;
        }
        mix_level_[t]=modulated_[t][6][0]/100.f;mix_delay_[t]=modulated_[t][3][3]*(1/127.f);mix_reverb_[t]=modulated_[t][3][4]*(1/127.f);
    }
    void sync_track(int t){
        effects_[t].controls(fx_effective_[t][0],fx_effective_[t][1]);amps_[t].controls(fx_effective_[t][2],tempo);inserts_[t].controls(fx_effective_[t][3]);
        for(int l=0;l<2;++l)lfos_[t][l].controls(fx_effective_[t][4+l],tempo);
        modulated_[t]=fx_effective_[t];update_track(t);
    }
    void reset_track(int t){glide_[t]={};glide_fx_[t]={};pending_head_[t]=pending_count_[t]=0;held_count_[t]=0;last_hit_step_[t]=-1;effects_[t].reset();amps_[t].reset();inserts_[t].reset();for(int l=0;l<2;++l)lfos_[t][l].reset(unsigned(t*2+l+1));engines[t]->modulation({});}
    int trigger_base[track_count][trigger_count];
    std::int8_t trigger_locks[track_count][step_count][trigger_count],trig[track_count][step_count]{},locks[track_count][step_count][8];
    int mute[track_count]{};
    std::array<std::atomic<int>, sizeof(InstrumentSnapshot)/sizeof(int)> state{};
    std::array<Command,256> commands{};
    std::atomic<unsigned> read{0}, write{0};
    std::atomic<unsigned long long> rendered{0};
    std::atomic<unsigned> version{0};
    // Single bounded control/audio exchange: 0 idle, 1 submitted, 2 complete.
    // ACCENT / SLIDE step patterns (layout as in Pattern): [0] ALL, [1] tracks with their own pattern, [2+t] that track's mask.
    struct Pending{std::uint64_t frame=0;int step=0;};
    std::array<std::array<Pending,32>,track_count> pending_{};std::array<int,track_count> pending_head_{},pending_count_{},last_hit_step_{};
    bool fill_=false;
    // Pulses wait here, sorted by time, until no later-scheduled step can still produce an earlier one; the engine queue must stay chronological.
    struct Held{double at=0;md::Hit hit;int step=0;};
    std::array<std::array<Held,64>,track_count> held_{};std::array<int,track_count> held_count_{};
    void hold(int t,double at,const md::Hit& hit,int k){
        auto& list=held_[t];int& n=held_count_[t];if(n==64)return;
        int i=n;while(i>0&&list[i-1].at>at){list[i]=list[i-1];--i;}
        list[i]={at,hit,k};++n;
    }
    void flush_held(int t,double horizon){
        auto& list=held_[t];int& n=held_count_[t];int used=0;
        while(used<n&&list[used].at<horizon){
            long delay=std::max(0L,std::lround(list[used].at-double(frame)));
            std::uint64_t at=engines[t]->position()+std::uint64_t(delay);
            if(engines[t]->enqueue_hit(at,list[used].hit))pending_push(t,at,list[used].step);
            ++used;
        }
        for(int i=used;i<n;++i)list[i-used]=list[i];
        n-=used;
    }
    void pending_push(int t,std::uint64_t frame,int k){if(pending_count_[t]==32){pending_head_[t]=(pending_head_[t]+1)%32;--pending_count_[t];}pending_[t][(pending_head_[t]+pending_count_[t])%32]={frame,k};++pending_count_[t];}
    int pending_step(int t,std::uint64_t position){while(pending_count_[t]&&pending_[t][pending_head_[t]].frame<position){last_hit_step_[t]=pending_[t][pending_head_[t]].step;pending_head_[t]=(pending_head_[t]+1)%32;--pending_count_[t];}return last_hit_step_[t];}
    int accent_amount_=8;StepMasks accent_{},slide_{};
    Timing timing_=default_timing();StepClock clock_;
    std::array<int,track_count> ahead_{};         // the step that already has its hits, -1 = none
    std::array<double,track_count> horizon_{};    // no later step can still have a hit before this
    double sixteenth()const{return 44100.0*60/(tempo*4);}
    double step_length(int t)const{return sixteenth()*StepClock::ticks_of(t,timing_)/ticks_per_step;}
    struct Glide{bool active=false;int from=0,delta=0;double start=0,end=1;};
    std::array<std::array<Glide,8>,track_count> glide_{};   // source controls
    std::array<std::array<std::array<Glide,8>,track_page_count>,track_count> glide_fx_{};   // filter, resonator, amp, FX, LFO pages
    std::uint64_t step_mask(const StepMasks& a,int t)const{return (a[1]>>t&1)?a[2+t]:a[0];}
    Pattern transfer_{};
    std::array<char,33> name_{{'U','N','T','I','T','L','E','D',0}};
    std::atomic<int> transfer_state_{0};
    bool transfer_replace_=false;
    PatternPart transfer_part_=PatternPart::Whole;
    int transfer_id_=0,transfer_expects_=-1;
    // Changing to another pattern: at once when stopped, else at the first step. A track's old sound rings until the track's next hit;
    // the new machine and settings are taken over there (adopt_sound). States: 0 idle, 1 queued, 2 changed (outgoing_ is ready for the
    // control owner), 3 control owner is writing, 4 audio owner is changing.
    Pattern incoming_{},outgoing_{};
    std::atomic<int> change_state_{0},incoming_id_{-1};
    std::atomic<int> pattern_id_{0};int outgoing_id_=0;
        std::array<bool,track_count> waiting_{},ring_mute_{};
    void adopt_sound(int t){
        if(!waiting_[t])return;
        waiting_[t]=false;
        md::Machine* machine=machine_pool[t*machine_count+assignments[t]].get();
        if(machine!=voices[t]){
            voices[t]=machine;engines[t]->~Engine();new(engines[t].get()) md::Engine(*machine,unsigned(t+1));
            effects_[t].reset();amps_[t].reset();inserts_[t].reset();
        }
        pending_head_[t]=pending_count_[t]=0;glide_[t]={};glide_fx_[t]={};
        engines[t]->enqueue_base(engines[t]->position(),base[t]);fx_effective_[t]=fx_base_[t];sync_track(t);
    }
    bool take_change(){
        int queued=1;if(!change_state_.compare_exchange_strong(queued,4))return false;
        capture_pattern(outgoing_);outgoing_id_=pattern_id_;
        const Pattern& p=incoming_;
        name_=p.name;tempo=p.tempo;accent_amount_=p.accent_amount;accent_=p.accent;slide_=p.slide;timing_=p.timing;
        master_base_=master_effective_=p.master;master_locks_=p.master_locks;
        master_.controls(master_effective_[0],master_effective_[1]);sends_.controls(master_effective_[2],master_effective_[3],tempo);
        for(int t=0;t<track_count;++t){
            const auto& track=p.tracks[t];
            if(!waiting_[t])ring_mute_[t]=mute[t]>>1&1;
            waiting_[t]=true;engines[t]->cancel();held_count_[t]=0;pending_head_[t]=pending_count_[t]=0;
            mute[t]=(mute[t]&1)|(p.mutes>>t&1)<<1;assignments[t]=track.machine;
            for(int c=0;c<8;++c)base[t][c]=track.source[c];
            fx_base_[t][0]=track.filter;fx_base_[t][1]=track.resonator;fx_base_[t][2]=track.amp;for(int page=3;page<track_page_count;++page)fx_base_[t][page]=track.extra[page-3];
            apply_steps(t,track);
        }
        pattern_id_=incoming_id_.load();change_state_.store(2);return true;
    }
    void apply_steps(int t,const PatternTrack& track){
        for(int c=0;c<trigger_count;++c)trigger_base[t][c]=track.trigger[c];
        for(int s=0;s<step_count;++s){
            const auto& step=track.steps[s];trig[t][s]=std::int8_t(step.trig);
            fx_locks_[t][s][0]=step.filter_locks;fx_locks_[t][s][1]=step.resonator_locks;fx_locks_[t][s][2]=step.amp_locks;
            for(int page=3;page<track_page_count;++page)fx_locks_[t][s][page]=step.extra_locks[page-3];
            for(int c=0;c<8;++c)locks[t][s][c]=step.source_locks[c];
            for(int c=0;c<trigger_count;++c)trigger_locks[t][s][c]=step.trigger_locks[c];
        }
    }
    int transfer_track_=0;
    void capture_pattern(Pattern& p) const {
        p.name=name_;p.tempo=tempo;p.accent_amount=accent_amount_;p.accent=accent_;p.slide=slide_;p.timing=timing_;p.mutes=0;for(int t=0;t<track_count;++t)p.mutes|=(mute[t]>>1&1)<<t;p.master=master_base_;p.master_locks=master_locks_;
        for(int t=0;t<track_count;++t){auto& track=p.tracks[t];track.machine=assignments[t];track.filter=fx_base_[t][0];track.resonator=fx_base_[t][1];track.amp=fx_base_[t][2];for(int p=0;p<4;++p)track.extra[p]=fx_base_[t][p+3];
            for(int c=0;c<8;++c)track.source[c]=base[t][c];
            for(int c=0;c<trigger_count;++c)track.trigger[c]=trigger_base[t][c];
            for(int s=0;s<step_count;++s){auto& step=track.steps[s];step.trig=trig[t][s];step.filter_locks=fx_locks_[t][s][0];step.resonator_locks=fx_locks_[t][s][1];step.amp_locks=fx_locks_[t][s][2];for(int p=0;p<4;++p)step.extra_locks[p]=fx_locks_[t][s][p+3];
                for(int c=0;c<8;++c)step.source_locks[c]=locks[t][s][c];
                for(int c=0;c<trigger_count;++c)step.trigger_locks[c]=trigger_locks[t][s][c];}
        }
    }
    void apply_pattern(const Pattern& p,PatternPart part,int target) {
        bool whole=part==PatternPart::Whole,kit=whole||part==PatternPart::Kit,sequence=whole||part==PatternPart::Sequence;
        if(whole)name_=p.name;
        if(sequence){accent_amount_=p.accent_amount;accent_=p.accent;slide_=p.slide;timing_=p.timing;for(int t=0;t<track_count;++t)mute[t]=(mute[t]&1)|(p.mutes>>t&1)<<1;}
        if(kit)master_base_=p.master;
        if(part==PatternPart::MasterPage)master_base_[0]=p.master[0];
        if(part==PatternPart::CompressorPage)master_base_[1]=p.master[1];
        if(part==PatternPart::DelayPage)master_base_[2]=p.master[2];
        if(part==PatternPart::ReverbPage)master_base_[3]=p.master[3];
        if(sequence)master_locks_=p.master_locks;
        if(kit||sequence)master_effective_=master_base_;
        if(part==PatternPart::MasterPage)master_effective_[0]=master_base_[0];
        if(part==PatternPart::CompressorPage)master_effective_[1]=master_base_[1];
        if(part==PatternPart::DelayPage)master_effective_[2]=master_base_[2];
        if(part==PatternPart::ReverbPage)master_effective_[3]=master_base_[3];
        master_.controls(master_effective_[0],master_effective_[1]);
        if(kit){sends_.reset();master_.reset();}
        if(sequence)tempo=p.tempo;
        sends_.controls(master_effective_[2],master_effective_[3],tempo); // Preserve transport phase and play/stop state.
        for(int t=0;t<track_count;++t){
            if(!kit&&!sequence&&part!=PatternPart::MixerPage&&t!=target)continue;
            adopt_sound(t);
            bool sound=kit||part==PatternPart::SourcePage||part==PatternPart::Preset;
            if(sound){
                // Existing instances are preallocated; no allocation or file IO.
                assignments[t]=p.tracks[t].machine;voices[t]=machine_pool[t*machine_count+assignments[t]].get();
                engines[t]->~Engine();new(engines[t].get()) Engine(*voices[t],unsigned(t+1));
                for(int c=0;c<8;++c)base[t][c]=p.tracks[t].source[c];
                engines[t]->enqueue_base(0,base[t]);
            }else if(sequence){engines[t]->reset();engines[t]->enqueue_base(0,base[t]);}
            for(int page=3;page<track_page_count;++page){
                bool selected=(page==3&&part==PatternPart::FxPage)||(page==4&&part==PatternPart::Lfo1Page)||(page==5&&part==PatternPart::Lfo2Page)||(page==6&&part==PatternPart::MixerPage);
                if(kit||(part==PatternPart::Preset&&page<6)||selected)fx_base_[t][page]=p.tracks[t].extra[page-3];
                if(selected)fx_effective_[t][page]=fx_base_[t][page];
            }
            if(kit||part==PatternPart::Preset||part==PatternPart::FilterPage)fx_base_[t][0]=p.tracks[t].filter;
            if(kit||part==PatternPart::Preset||part==PatternPart::ResonatorPage)fx_base_[t][1]=p.tracks[t].resonator;
            if(kit||part==PatternPart::Preset||part==PatternPart::AmpPage)fx_base_[t][2]=p.tracks[t].amp;
            if(part==PatternPart::AmpPage)fx_effective_[t][2]=fx_base_[t][2];
            if(kit||sequence||part==PatternPart::Preset)fx_effective_[t]=fx_base_[t];
            else if(part==PatternPart::FilterPage)fx_effective_[t][0]=fx_base_[t][0];
            else if(part==PatternPart::ResonatorPage)fx_effective_[t][1]=fx_base_[t][1];
            if(kit||sequence||part==PatternPart::Preset)reset_track(t);
            sync_track(t);
            if(part==PatternPart::TriggerPage)for(int c=0;c<trigger_count;++c)trigger_base[t][c]=p.tracks[t].trigger[c];
            if(sequence)apply_steps(t,p.tracks[t]);
        }
    }
    bool playing=false; int step=-1, tempo=120;
    double due_=0; unsigned long long frame=0;
public:
    // Control owner submits once, then polls. The command queue establishes
    // ordering with edits; audio publishes completion before control reads data.
    // expects: replace only while that pattern number is playing (-1: whichever is); finish_pattern tells which one it was.
    bool begin_pattern(const Pattern* replacement=nullptr,PatternPart part=PatternPart::Whole,int track=0,int expects=-1){
        if(transfer_state_.load()!=0||track<0||track>=track_count||int(part)<0||int(part)>16)return false;
        if(replacement&&!valid_pattern(*replacement))return false;
        transfer_replace_=replacement!=nullptr;transfer_part_=part;transfer_track_=track;transfer_expects_=expects;
        if(replacement)transfer_=*replacement;
        transfer_state_.store(1);
        if(!input({CommandKind::PatternTransfer})){transfer_state_.store(0);return false;}
        return true;
    }
    // id: the pattern number the capture belongs to; a queued change can fall between any two transfers.
    bool finish_pattern(Pattern& result,int* id=nullptr){
        if(transfer_state_.load()!=2)return false;
        result=transfer_;if(id)*id=transfer_id_;transfer_state_.store(0);return true;
    }
    // Control owner. A newer request replaces a waiting one; false while a finished change has not been collected.
    bool queue_pattern(const Pattern& p,int id){
        if(!valid_pattern(p))return false;
        int from=0;if(!change_state_.compare_exchange_strong(from,3)){from=1;if(!change_state_.compare_exchange_strong(from,3))return false;}
        incoming_=p;incoming_id_.store(id);change_state_.store(1);return true;
    }
    int current_pattern()const{return pattern_id_.load();}   // ahead of the snapshot right after a change
    bool cancel_change(){int queued=1;return change_state_.compare_exchange_strong(queued,0);}
    // After a change: the pattern that was left, with its last edits.
    bool finish_change(Pattern& left,int& id){
        if(change_state_.load()!=2)return false;
        left=outgoing_;id=outgoing_id_;change_state_.store(0);return true;
    }
    unsigned long long frames() const {return rendered.load();}
    Instrument() {
        for(int t=0;t<track_count;++t) {
            fx_base_[t]=track_defaults;fx_effective_[t]=fx_base_[t];
            for(auto& step:fx_locks_[t])for(auto& page:step)page.fill(-1);
            for(int c=0;c<trigger_count;++c)trigger_base[t][c]=trigger_defaults[c];
            if(t==2)trigger_base[t][0]=48;
            for(int m=0;m<machine_count;++m){
                if(m==2)machine_pool[t*machine_count+m]=std::make_unique<md::FmStat>();
                else if(m==bohm_index)machine_pool[t*machine_count+m]=std::make_unique<md::BohmKick>();
                else if(m>=tr808_first&&m<tr808_first+tr808_count)machine_pool[t*machine_count+m]=std::make_unique<md::Tr808>(m-tr808_first);
                else if(mono_models[m]>=0)machine_pool[t*machine_count+m]=std::make_unique<md::MonoSynth>(mono_models[m]);
                else {const char* name=machine_names[m];auto& storage=memory[t*machine_count+m];storage.resize((md::EfmBd::required_bytes(name)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));machine_pool[t*machine_count+m]=std::make_unique<md::EfmBd>(storage.data(),storage.size()*sizeof(std::max_align_t),name);}
            }
            voices[t]=machine_pool[t*machine_count+assignments[t]].get();
            engines[t]=std::make_unique<md::Engine>(*voices[t],unsigned(t+1));for(int c=0;c<8;++c)base[t][c]=machine_defaults[assignments[t]][c];
            engines[t]->enqueue_base(0,base[t]);
            for(int s=0;s<step_count;++s) { trig[t][s]= t>=3||s>=16?0:t ? (t==2 ? (s==2 || s==6 || s==10 || s==14) : (s==4 || s==12)) : s%4==0; for(int c=0;c<8;++c) locks[t][s][c]=-1; for(int c=0;c<trigger_count;++c)trigger_locks[t][s][c]=-1; }
        }
        for(auto& step:master_locks_)for(auto& page:step)page.fill(-1);
        for(int t=0;t<track_count;++t){reset_track(t);sync_track(t);}
        master_.controls(master_effective_[0],master_effective_[1]);
        publish();
    }
    void publish() {
        version.fetch_add(1);
        InstrumentSnapshot snapshot{};
        for(int p=0;p<global_page_count;++p)for(int c=0;c<8;++c){snapshot.master_base[p][c]=master_base_[p][c];for(int s=0;s<step_count;++s)snapshot.master_locks[s][p][c]=master_locks_[s][p][c];}
        for(int i=0;i<33;++i)snapshot.pattern_name[i]=static_cast<unsigned char>(name_[i]);
        snapshot.pattern=pattern_id_;snapshot.queued=change_state_.load()==1?incoming_id_.load():-1;
        snapshot.playing=playing; snapshot.step=step; snapshot.tempo=tempo;
        snapshot.accent_amount=accent_amount_;for(int i=0;i<18;++i){snapshot.accent[i]=accent_[i];snapshot.slide[i]=slide_[i];}
        snapshot.timing=timing_;for(int t=0;t<track_count;++t)snapshot.track_step[t]=playing?clock_.step(t):-1;
        for(int t=0;t<track_count;++t) {
            auto& track=snapshot.tracks[t];track.muted=mute[t];track.machine=assignments[t];
            for(int c=0;c<8;++c){track.source_base[c]=base[t][c];track.filter_base[c]=fx_base_[t][0][c];track.resonator_base[c]=fx_base_[t][1][c];track.amp_base[c]=fx_base_[t][2][c];}
            for(int p=0;p<4;++p)for(int c=0;c<8;++c)track.extra_base[p][c]=fx_base_[t][p+3][c];
            for(int c=0;c<trigger_count;++c)track.trigger_base[c]=trigger_base[t][c];
            for(int s=0;s<step_count;++s) {
                for(int p=0;p<4;++p)for(int c=0;c<8;++c)track.steps[s].extra_locks[p][c]=fx_locks_[t][s][p+3][c];
                track.steps[s].trig=trig[t][s];
                for(int c=0;c<8;++c){track.steps[s].filter_locks[c]=fx_locks_[t][s][0][c];track.steps[s].resonator_locks[c]=fx_locks_[t][s][1][c];track.steps[s].amp_locks[c]=fx_locks_[t][s][2][c];}
                for(int c=0;c<8;++c)track.steps[s].source_locks[c]=locks[t][s][c];
                for(int c=0;c<trigger_count;++c)track.steps[s].trigger_locks[c]=trigger_locks[t][s][c];
            }
        }
        std::array<int,sizeof(InstrumentSnapshot)/sizeof(int)> scalars;
        std::memcpy(scalars.data(),&snapshot,sizeof snapshot);
        for(unsigned i=0;i<scalars.size();++i)state[i]=scalars[i];
        version.fetch_add(1);
    }
    void snapshot(InstrumentSnapshot& out) const {
        std::array<int,sizeof(InstrumentSnapshot)/sizeof(int)> scalars;
        for(;;) {
            unsigned v=version.load();if(v&1)continue;
            for(unsigned i=0;i<scalars.size();++i)scalars[i]=state[i].load();
            if(v==version.load())break;
        }
        std::memcpy(&out,scalars.data(),sizeof out);
    }
    InstrumentSnapshot look() const {InstrumentSnapshot s;snapshot(s);return s;}
    bool input(Command c) {
        if(int(c.kind)<0 || int(c.kind)>int(CommandKind::ExtendPage) || c.track<0 || c.track>=track_count || c.step<0 || c.step>=step_count || c.control<0 || c.control>=((c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock)?track_page_count*8:(c.kind==CommandKind::MasterBase||c.kind==CommandKind::MasterLock)?global_page_count*8:8) || c.value<0 || c.value>(c.kind==CommandKind::ToggleMuteMask||c.kind==CommandKind::FlagMask?65535:c.kind==CommandKind::AssignMachine?machine_count-1:c.kind==CommandKind::Timing?longest_cycle:c.kind==CommandKind::SetStep||c.kind==CommandKind::SlideValue||c.kind==CommandKind::NameChar?127:c.kind==CommandKind::AccentAmount?15:(c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock)?3:1))return false;
        if((c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock) && c.control>=trigger_count)return false;
        if(c.kind==CommandKind::ExtendPage&&(c.step>=max_pages||c.control>=max_pages))return false;
        unsigned w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
        if(w-r==commands.size()) return false;
        commands[w%commands.size()]=c;write.store(w+1,std::memory_order_release);return true;
    }
    void process_commands() {
        unsigned r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);
        while(r!=w) {
            auto c=commands[r++%commands.size()];
            if(c.kind==CommandKind::PatternTransfer){
                if(transfer_replace_&&(transfer_expects_<0||transfer_expects_==pattern_id_))apply_pattern(transfer_,transfer_part_,transfer_track_);
                capture_pattern(transfer_);transfer_id_=pattern_id_;transfer_state_.store(2);
            }
            if(c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock){
                int page=c.control/8,control=c.control%8;
                std::int8_t& lock=fx_locks_[c.track][c.step][page][control];int& base_value=fx_base_[c.track][page][control];
                const int old=c.kind==CommandKind::FxBase||lock<0?base_value:lock;
                const int v=page==2&&control==4?amp_frequency_step(old,tempo,c.value%2,c.value>=2):std::clamp(old+(c.value%2?1:-1),fx_min(page,control),fx_max(page,control));
                if(c.kind==CommandKind::FxLock)lock=std::int8_t(v);else base_value=v;
                if(c.kind==CommandKind::FxBase&&!waiting_[c.track]){fx_effective_[c.track][page][control]=v;sync_track(c.track);}
            }
            if(c.kind==CommandKind::MasterBase||c.kind==CommandKind::MasterLock){
                int p=c.control/8,k=c.control%8;std::int8_t& lock=master_locks_[c.step][p][k];
                const int v=std::clamp((c.kind==CommandKind::MasterBase||lock<0?master_base_[p][k]:lock)+(c.value?1:-1),master_min(p,k),master_max(p,k));
                if(c.kind==CommandKind::MasterBase)master_base_[p][k]=v;else lock=std::int8_t(v);
                if(c.kind==CommandKind::MasterBase){master_effective_[p][k]=v;master_.controls(master_effective_[0],master_effective_[1]);sends_.controls(master_effective_[2],master_effective_[3],tempo);}
            }
            if(c.kind==CommandKind::ToggleMuteMask)for(int t=0;t<track_count;++t)if(c.value&(1<<t))toggle_mute(t,c.control&1);
            if(c.kind==CommandKind::AssignMachine){
                // All candidate instances are prepared before audio starts.
                int t=c.track;adopt_sound(t);reset_track(t);assignments[t]=c.value;voices[t]=machine_pool[t*machine_count+c.value].get();
                engines[t]->~Engine();new(engines[t].get()) md::Engine(*voices[t],unsigned(t+1));
                for(int c=0;c<8;++c)base[t][c]=machine_defaults[assignments[t]][c];engines[t]->enqueue_base(0,base[t]);
                for(auto& row:locks[t])for(auto& v:row)v=-1;
            }
            if(c.kind==CommandKind::Play) {playing=true;step=-1;restart(double(frame));}
            if(c.kind==CommandKind::Stop) {for(int t=0;t<track_count;++t){adopt_sound(t);reset_track(t);}sends_.reset();master_.reset();playing=false;step=-1;for(int t=0;t<track_count;++t){engines[t]->reset();engines[t]->enqueue_base(0,base[t]);}}
            if(c.kind==CommandKind::SourceBase) {base[c.track][c.control]=std::clamp(int(base[c.track][c.control])+(c.value?1:-1),0,127);if(!waiting_[c.track])engines[c.track]->enqueue_base(engines[c.track]->position(),base[c.track]);}
            if(c.kind==CommandKind::ToggleStep) {trig[c.track][c.step]=!trig[c.track][c.step];if(!trig[c.track][c.step])clear_locks(c.track,c.step);}
            if(c.kind==CommandKind::SetStep) {   // control: 1 = trig on, 0 = off; value: velocity 1..127 (kept as the VEL lock unless it equals the track VEL)
                bool on=c.control!=0&&c.value>0;
                if(!on&&trig[c.track][c.step]){trig[c.track][c.step]=0;clear_locks(c.track,c.step);}
                if(on){trig[c.track][c.step]=1;trigger_locks[c.track][c.step][1]=std::int8_t(c.value==trigger_base[c.track][1]?-1:std::clamp(c.value,0,127));}
            }
            if(c.kind==CommandKind::Flag) {
                auto& a=(c.control==0||c.control==1||c.control==4)?accent_:slide_;
                if(c.control==0||c.control==2)a[0]^=std::uint64_t(1)<<c.step;
                else if(c.control==1||c.control==3){if(!(a[1]>>c.track&1)){a[1]|=1<<c.track;a[2+c.track]=a[0];}a[2+c.track]^=std::uint64_t(1)<<c.step;}
                else if(c.control==4||c.control==5)a[1]&=~(std::uint64_t(1)<<c.track);
            }
            if(c.kind==CommandKind::FlagMask&&c.control<4){
                auto& a=c.control<2?accent_:slide_;
                const int shift=c.step/page_steps*page_steps;
                const auto page=[&](std::uint64_t& mask){mask=(mask&~(std::uint64_t(0xFFFF)<<shift))|std::uint64_t(c.value)<<shift;};
                if(c.control&1){if(!(a[1]>>c.track&1)){a[1]|=1u<<c.track;a[2+c.track]=a[0];}page(a[2+c.track]);}else page(a[0]);
            }
            if(c.kind==CommandKind::Timing)set_timing(timing_,c.control,c.track,c.value);
            if(c.kind==CommandKind::ExtendPage)extend_page(c.control,c.step,c.value?-1:c.track);
            if(c.kind==CommandKind::AccentAmount)accent_amount_=std::clamp(c.value,0,15);
            if(c.kind==CommandKind::SlideValue){
                std::int8_t* lock=nullptr;int lo=0,hi=127;
                for(int k=0;k<8&&!lock;++k)if(locks[c.track][c.step][k]>=0)lock=&locks[c.track][c.step][k];
                for(int pg=0;pg<track_page_count&&!lock;++pg)for(int k=0;k<8&&!lock;++k)if(fx_locks_[c.track][c.step][pg][k]>=0){lock=&fx_locks_[c.track][c.step][pg][k];lo=fx_min(pg,k);hi=fx_max(pg,k);}
                if(lock)*lock=std::int8_t(std::clamp(c.value,lo,hi));
            }
            if(c.kind==CommandKind::SourceLock) {auto& v=locks[c.track][c.step][c.control];v=std::int8_t(std::clamp((v<0?int(base[c.track][c.control]):v)+(c.value?1:-1),0,127));}
            if(c.kind==CommandKind::Mute) toggle_mute(c.track,c.control&1);
            if(c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock){
                std::int8_t& lock=trigger_locks[c.track][c.step][c.control];int& base_value=trigger_base[c.track][c.control];
                const int v=turn_trigger(c.control,c.kind==CommandKind::TriggerBase||lock<0?base_value:lock,c.value?1:-1);
                if(c.kind==CommandKind::TriggerBase)base_value=v;else lock=std::int8_t(v);
            }
            if(c.kind==CommandKind::Fill)fill_=c.value!=0;
            if(c.kind==CommandKind::NameChar){if(c.value)name_[c.step]=char(c.value);else std::fill(name_.begin()+c.step,name_.end(),char(0));}
            if(c.kind==CommandKind::Tempo){tempo=std::clamp(tempo+(c.value?1:-1),30,300);sends_.controls(master_effective_[2],master_effective_[3],tempo);for(int t=0;t<track_count;++t)sync_track(t);}
        }
        read.store(r,std::memory_order_release);
        if(!playing)take_change();   // after the edits, which still belong to the old pattern
        else due_=clock_.due(sixteenth(),timing_);
    }
    void clear_locks(int t,int s){for(auto& v:locks[t][s])v=-1;for(auto& v:trigger_locks[t][s])v=-1;for(auto& page:fx_locks_[t][s])page.fill(-1);}
    // One track, or -1: all of them, and what they share.
    void extend_page(int from,int to,int only){
        const int a=from*page_steps,b=to*page_steps;
        for(int t=0;t<track_count;++t)if(only<0||only==t){
            if(std::any_of(trig[t]+b,trig[t]+b+page_steps,[](int v){return v!=0;}))continue;
            for(int s=0;s<page_steps;++s){
                trig[t][b+s]=trig[t][a+s];fx_locks_[t][b+s]=fx_locks_[t][a+s];
                std::copy_n(locks[t][a+s],8,locks[t][b+s]);std::copy_n(trigger_locks[t][a+s],int(trigger_count),trigger_locks[t][b+s]);
            }
            extend_mask(accent_[2+t],from,to);extend_mask(slide_[2+t],from,to);
        }
        if(only>=0)return;
        extend_mask(accent_[0],from,to);extend_mask(slide_[0],from,to);
        for(int s=0;s<page_steps;++s)for(const auto& page:master_locks_[b+s])if(page!=no_locks)return;
        for(int s=0;s<page_steps;++s)master_locks_[b+s]=master_locks_[a+s];
    }
    void restart(double at){clock_.start(at);ahead_.fill(-1);due_=at;}
    void toggle_mute(int t,int mode){mute[t]^=1<<mode;if(mode)ring_mute_[t]=mute[t]>>1&1;}
    bool silent(int t)const{return (mute[t]&1)||(waiting_[t]?ring_mute_[t]:(mute[t]>>1&1)!=0);}
    // Queue the hits of step k, whose nominal time is t0 (in frames), one step ahead so MICR can pull a hit before the grid.
    void schedule_step(int t,int k,double t0,int cycle){
        if(!trig[t][k]||mute[t])return;
        int tv[trigger_count];for(int c=0;c<trigger_count;++c)tv[c]=trigger_locks[t][k][c]<0?trigger_base[t][c]:trigger_locks[t][k][c];
        int gate=eidx(tv[7],4);if(gate==3)return;   // REST
        int cond=eidx(tv[3],cond_count),probability=100;
        if(cond>=1&&cond<=4)probability=cond_percent[cond];
        else if(cond>=5&&cond<=13){if(cycle%cond_loop[cond-5][1]!=cond_loop[cond-5][0]-1)return;}
        else if(cond==14){if(!fill_)return;}else if(cond==15){if(fill_)return;}
        else if(cond==16){if(cycle!=0)return;}else if(cond==17){if(cycle==0)return;}
        const double len=step_length(t),gate_len=len*len_steps(tv[2]),period=len*rate_sixths[eidx(tv[5],8)]/6.0,micro=len*(tv[6]-64)/128.0;
        int pulses=gate==0?1:pulses_of(tv[4]);
        md::Hit h;h.trigger.note=tv[0];h.trigger.velocity=std::min(127,tv[1]+((step_mask(accent_,t)>>k&1)?accent_amount_*6:0));h.trigger.probability=probability;
        for(int c=0;c<8;++c)if(locks[t][k][c]>=0){h.lock_mask|=1<<c;h.locks[c]=locks[t][k][c];}
        int count=gate==2?1:pulses;
        for(int i=0;i<count;++i){
            double tf=t0+micro+i*period;
            double gs=gate==2?gate_len+(pulses-1)*period:gate==1&&i+1<pulses?std::min(gate_len,period):gate_len;
            h.trigger.gate_samples=std::max(1,int(std::lround(gs)));
            hold(t,tf,h,k);
        }
    }
    void tick(){
        if(clock_.change_point(timing_)){
            const double at=clock_.time(0,sixteenth(),timing_,true);
            if(take_change())restart(at);          // the new pattern starts here, with its own tempo and lengths
        }
        const double len=sixteenth();
        const unsigned lanes=clock_.arrive(len,timing_);
        if(lanes>>StepClock::master&1){
            step=clock_.step(StepClock::master);
            for(int p=0;p<global_page_count;++p)for(int c=0;c<8;++c)master_effective_[p][c]=master_locks_[step][p][c]<0?master_base_[p][c]:master_locks_[step][p][c];
            master_.controls(master_effective_[0],master_effective_[1]);sends_.controls(master_effective_[2],master_effective_[3],tempo);
        }
        for(int t=0;t<track_count;++t)if(lanes>>t&1){
            // A step gets its hits one step ahead. Not so at the start, after a change of length, or if another pattern may start first.
            if(ahead_[t]!=clock_.step(t))schedule_step(t,clock_.step(t),clock_.time(0,len,timing_),clock_.cycle(t));
            const auto next=clock_.next(t,timing_);
            const double at=clock_.time(next.ticks,len,timing_,next.wraps);
            const bool open=next.change&&change_state_.load()==1;
            if(!open)schedule_step(t,next.step,at,next.cycle);
            ahead_[t]=open?-1:next.step;
            const int after=clock_.after(t,next,timing_);
            horizon_[t]=(next.wraps?at+after*len/ticks_per_step:clock_.time(next.ticks+after,len,timing_))-.5*step_length(t);
            if(!waiting_[t])flush_held(t,horizon_[t]);
        }
        clock_.advance(len);due_=clock_.due(len,timing_);
    }
    void render(float* out,unsigned n) {
        process_commands();
        // Sample clock is owned here, independent of browser polling.
        for(unsigned i=0;i<n;++i,++frame) {
            if(playing&&double(frame)>=due_)tick();
            float sum=0,sum_right=0,dl=0,dr=0,rl=0,rr=0,sidechain=0;
            for(int t=0;t<track_count;++t){
                for(int l=0;l<2;++l)lfos_[t][l].tick();
                if(frame%16==0)update_track(t);
                if(waiting_[t]&&held_count_[t]&&held_[t][0].at-double(frame)<.5){adopt_sound(t);flush_held(t,horizon_[t]);}
                float v=0;voices[t]->external_note(engines[(t+track_count-1)%track_count]->last_note());unsigned hits=engines[t]->hits();engines[t]->render(&v,1);
                if(engines[t]->hits()!=hits){
                    int hs=pending_step(t,engines[t]->position());
                    for(int page=0;page<track_page_count;++page)for(int c=0;c<8;++c)fx_effective_[t][page][c]=hs>=0&&fx_locks_[t][hs][page][c]>=0?fx_locks_[t][hs][page][c]:fx_base_[t][page][c];
                    glide_[t]={};glide_fx_[t]={};
                    if(hs>=0&&(step_mask(slide_,t)>>hs&1)){
                        const double len=step_length(t);const int length=timing_.length_of(t);
                        for(int c=0;c<8;++c)if(locks[t][hs][c]>=0)for(int d=1;d<=length;++d){int k=(hs+d)%length;
                            if(trig[t][k]&&locks[t][k][c]>=0){glide_[t][c]={true,locks[t][hs][c],locks[t][k][c]-locks[t][hs][c],double(frame),double(frame)+d*len};break;}}
                        for(int pg=0;pg<track_page_count;++pg)for(int c=0;c<8;++c)if(fx_locks_[t][hs][pg][c]>=0)for(int d=1;d<=length;++d){int k=(hs+d)%length;
                            if(trig[t][k]&&fx_locks_[t][k][pg][c]>=0){glide_fx_[t][pg][c]={true,fx_locks_[t][hs][pg][c],fx_locks_[t][k][pg][c]-fx_locks_[t][hs][pg][c],double(frame),double(frame)+d*len};break;}}
                    }
                    sync_track(t);for(int l=0;l<2;++l)lfos_[t][l].trigger();update_track(t);effects_[t].trigger(engines[t]->last_note());amps_[t].trigger(engines[t]->gate_remaining());
                }
                v=effects_[t].process_resonator(v);
                v=effects_[t].process_filter(v);
                v=amps_[t].process(inserts_[t].distort(inserts_[t].reduce(v)));
                if(!silent(t)){const float level=mix_level_[t];
                    float left=v*amps_[t].left*level,right=v*amps_[t].right*level;sum+=left;sum_right+=right;
                    dl+=left*mix_delay_[t];dr+=right*mix_delay_[t];rl+=left*mix_reverb_[t];rr+=right*mix_reverb_[t];
                    if(master_effective_[1][5]==t+1)sidechain=(left+right)*.5f*.2f;
                }
            }
            float delay_l,delay_r,reverb_l,reverb_r;sends_.process(dl,dr,rl,rr,delay_l,delay_r,reverb_l,reverb_r);
            sum=(sum+delay_l+reverb_l)*.2f;
            sum_right=(sum_right+delay_r+reverb_r)*.2f;
            master_.process(sum,sum_right,sidechain,master_effective_[1][5]!=0);float volume=master_effective_[0][0]/100.f;
            out[i*2]=std::clamp(sum*volume,-1.0f,1.0f);out[i*2+1]=std::clamp(sum_right*volume,-1.0f,1.0f);
        }
        rendered.fetch_add(n,std::memory_order_relaxed);publish();
    }
};
}
