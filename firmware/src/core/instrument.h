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
#include <array>
#include <atomic>
#include <algorithm>
#include <vector>
#include <memory>
#include <cmath>
#include <cstring>
namespace md {
constexpr int track_count = 16, step_count = 16;
enum class CommandKind { Play, Stop, SourceBase, ToggleStep, SourceLock, Mute, Tempo, TriggerBase, TriggerLock, AssignMachine, ToggleMuteMask, PatternTransfer, FxBase, FxLock, MasterBase, MasterLock, SetStep, Flag, AccentAmount, SlideValue };
struct Command { CommandKind kind; int track=0, step=0, control=0, value=0; };
struct StepSnapshot { int trig; int source_locks[8]; int trigger_locks[4]; int filter_locks[8],resonator_locks[8],amp_locks[8]; int extra_locks[4][8]; };
struct TrackSnapshot { int muted; int machine; int source_base[8]; int trigger_base[4]; int filter_base[8],resonator_base[8],amp_base[8]; int extra_base[4][8]; StepSnapshot steps[step_count]; };
struct InstrumentSnapshot { int playing, step, tempo; TrackSnapshot tracks[track_count]; int master_base[global_page_count][8],master_locks[step_count][global_page_count][8]; int pattern_name[33]; int accent_amount, accent[18], slide[18]; };
static_assert(sizeof(InstrumentSnapshot) % sizeof(int) == 0);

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
    std::array<std::array<std::array<FxValues,track_page_count>,step_count>,track_count> fx_locks_{};
    std::array<TrackInsert,track_count> inserts_;
    std::array<std::array<Lfo,2>,track_count> lfos_;
    std::array<std::array<FxValues,track_page_count>,track_count> modulated_{};
    std::array<FxValues,global_page_count> master_base_=master_page_defaults,master_effective_=master_page_defaults;
    std::array<std::array<FxValues,global_page_count>,step_count> master_locks_{};
    SendBus sends_;
    MasterProcessor master_;
    void update_track(int t){
        auto values=fx_effective_[t];std::array<int,8> source{};
        for(int l=0;l<2;++l){const auto& controls=values[4+l];int dest=controls[3];int offset=int(std::lround(lfo_outputs_[t][l]));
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
        if(values!=modulated_[t]){effects_[t].controls(values[0],values[1]);amps_[t].controls(values[2],tempo);inserts_[t].controls(values[3]);modulated_[t]=values;}
    }
    std::array<std::array<float,2>,track_count> lfo_outputs_{};
    void sync_track(int t){
        effects_[t].controls(fx_effective_[t][0],fx_effective_[t][1]);amps_[t].controls(fx_effective_[t][2],tempo);inserts_[t].controls(fx_effective_[t][3]);
        for(int l=0;l<2;++l)lfos_[t][l].controls(fx_effective_[t][4+l],tempo);
        modulated_[t]=fx_effective_[t];update_track(t);
    }
    void reset_track(int t){glide_[t]={};glide_fx_[t]={};effects_[t].reset();amps_[t].reset();inserts_[t].reset();lfo_outputs_[t]={};for(int l=0;l<2;++l)lfos_[t][l].reset(unsigned(t*2+l+1));engines[t]->modulation({});}
    int trigger_base[track_count][4]{{60,127,16,100},{60,127,16,100},{48,127,16,100}};
    int trigger_locks[track_count][16][4];
    int trig[track_count][16]{}, locks[track_count][16][8], mute[track_count]{};
    std::array<std::atomic<int>, sizeof(InstrumentSnapshot)/sizeof(int)> state{};
    std::array<Command,256> commands{};
    std::atomic<unsigned> read{0}, write{0};
    std::atomic<unsigned long long> rendered{0};
    std::atomic<unsigned> version{0};
    // Single bounded control/audio exchange: 0 idle, 1 submitted, 2 complete.
    // ACCENT / SLIDE step patterns (layout as in Pattern): [0] ALL, [1] tracks with their own pattern, [2+t] that track's mask.
    int accent_amount_=8;std::array<int,18> accent_{},slide_{};
    struct Glide{bool active=false;int from=0,delta=0;double start=0,end=1;};
    std::array<std::array<Glide,8>,track_count> glide_{};   // source controls
    std::array<std::array<std::array<Glide,8>,track_page_count>,track_count> glide_fx_{};   // filter, resonator, amp, FX, LFO pages
    unsigned step_mask(const std::array<int,18>& a,int t)const{return unsigned((a[1]>>t&1)?a[2+t]:a[0]);}
    Pattern transfer_{};
    std::array<char,33> name_{{'U','N','T','I','T','L','E','D',0}};
    std::atomic<int> transfer_state_{0};
    bool transfer_replace_=false;
    PatternPart transfer_part_=PatternPart::Whole;
    int transfer_track_=0;
    void capture_pattern(Pattern& p) const {
        p.name=name_;p.tempo=tempo;p.accent_amount=accent_amount_;p.accent=accent_;p.slide=slide_;p.master=master_base_;p.master_locks=master_locks_;
        for(int t=0;t<track_count;++t){auto& track=p.tracks[t];track.machine=assignments[t];track.filter=fx_base_[t][0];track.resonator=fx_base_[t][1];track.amp=fx_base_[t][2];for(int p=0;p<4;++p)track.extra[p]=fx_base_[t][p+3];
            for(int c=0;c<8;++c)track.source[c]=base[t][c];
            for(int c=0;c<4;++c)track.trigger[c]=trigger_base[t][c];
            for(int s=0;s<step_count;++s){auto& step=track.steps[s];step.trig=trig[t][s];step.filter_locks=fx_locks_[t][s][0];step.resonator_locks=fx_locks_[t][s][1];step.amp_locks=fx_locks_[t][s][2];for(int p=0;p<4;++p)step.extra_locks[p]=fx_locks_[t][s][p+3];
                for(int c=0;c<8;++c)step.source_locks[c]=locks[t][s][c];
                for(int c=0;c<4;++c)step.trigger_locks[c]=trigger_locks[t][s][c];}
        }
    }
    void apply_pattern(const Pattern& p,PatternPart part,int target) {
        bool whole=part==PatternPart::Whole,kit=whole||part==PatternPart::Kit,sequence=whole||part==PatternPart::Sequence;
        if(whole)name_=p.name;
        if(sequence){accent_amount_=p.accent_amount;accent_=p.accent;slide_=p.slide;}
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
            if(sequence||part==PatternPart::TriggerPage)for(int c=0;c<4;++c)trigger_base[t][c]=p.tracks[t].trigger[c];
            if(sequence)for(int s=0;s<step_count;++s){trig[t][s]=p.tracks[t].steps[s].trig;fx_locks_[t][s][0]=p.tracks[t].steps[s].filter_locks;fx_locks_[t][s][1]=p.tracks[t].steps[s].resonator_locks;fx_locks_[t][s][2]=p.tracks[t].steps[s].amp_locks;for(int page=3;page<track_page_count;++page)fx_locks_[t][s][page]=p.tracks[t].steps[s].extra_locks[page-3];
                for(int c=0;c<8;++c)locks[t][s][c]=p.tracks[t].steps[s].source_locks[c];
                for(int c=0;c<4;++c)trigger_locks[t][s][c]=p.tracks[t].steps[s].trigger_locks[c];}
        }
    }
    bool playing=false; int step=-1, tempo=120;
    double next=0; unsigned long long frame=0;
public:
    // Control owner submits once, then polls. The command queue establishes
    // ordering with edits; audio publishes completion before control reads data.
    bool begin_pattern(const Pattern* replacement=nullptr,PatternPart part=PatternPart::Whole,int track=0){
        if(transfer_state_.load()!=0||track<0||track>=track_count||int(part)<0||int(part)>16)return false;
        if(replacement&&!valid_pattern(*replacement))return false;
        transfer_replace_=replacement!=nullptr;transfer_part_=part;transfer_track_=track;
        if(replacement)transfer_=*replacement;
        transfer_state_.store(1);
        if(!input({CommandKind::PatternTransfer})){transfer_state_.store(0);return false;}
        return true;
    }
    bool finish_pattern(Pattern& result){
        if(transfer_state_.load()!=2)return false;
        result=transfer_;transfer_state_.store(0);return true;
    }
    unsigned long long frames() const {return rendered.load();}
    Instrument() {
        for(int t=0;t<track_count;++t) {
            fx_base_[t]=track_defaults;fx_effective_[t]=fx_base_[t];
            for(auto& step:fx_locks_[t])for(auto& page:step)page.fill(-1);
            if(t>=3){trigger_base[t][0]=60;trigger_base[t][1]=127;trigger_base[t][2]=16;trigger_base[t][3]=100;}
            for(int m=0;m<machine_count;++m){
                if(m==2)machine_pool[t*machine_count+m]=std::make_unique<md::FmStat>();
                else if(m==bohm_index)machine_pool[t*machine_count+m]=std::make_unique<md::BohmKick>();
                else if(mono_models[m]>=0)machine_pool[t*machine_count+m]=std::make_unique<md::MonoSynth>(mono_models[m]);
                else {const char* name=machine_names[m];auto& storage=memory[t*machine_count+m];storage.resize((md::EfmBd::required_bytes(name)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));machine_pool[t*machine_count+m]=std::make_unique<md::EfmBd>(storage.data(),storage.size()*sizeof(std::max_align_t),name);}
            }
            voices[t]=machine_pool[t*machine_count+assignments[t]].get();
            engines[t]=std::make_unique<md::Engine>(*voices[t],unsigned(t+1));for(int c=0;c<8;++c)base[t][c]=machine_defaults[assignments[t]][c];
            engines[t]->enqueue_base(0,base[t]);
            for(int s=0;s<16;++s) { trig[t][s]= t>=3?0:t ? (t==2 ? (s==2 || s==6 || s==10 || s==14) : (s==4 || s==12)) : s%4==0; for(int c=0;c<8;++c) locks[t][s][c]=-1; for(int c=0;c<4;++c)trigger_locks[t][s][c]=-1; }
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
        snapshot.playing=playing; snapshot.step=step; snapshot.tempo=tempo;
        snapshot.accent_amount=accent_amount_;for(int i=0;i<18;++i){snapshot.accent[i]=accent_[i];snapshot.slide[i]=slide_[i];}
        for(int t=0;t<track_count;++t) {
            auto& track=snapshot.tracks[t];track.muted=mute[t];track.machine=assignments[t];
            for(int c=0;c<8;++c){track.source_base[c]=base[t][c];track.filter_base[c]=fx_base_[t][0][c];track.resonator_base[c]=fx_base_[t][1][c];track.amp_base[c]=fx_base_[t][2][c];}
            for(int p=0;p<4;++p)for(int c=0;c<8;++c)track.extra_base[p][c]=fx_base_[t][p+3][c];
            for(int c=0;c<4;++c)track.trigger_base[c]=trigger_base[t][c];
            for(int s=0;s<step_count;++s) {
                for(int p=0;p<4;++p)for(int c=0;c<8;++c)track.steps[s].extra_locks[p][c]=fx_locks_[t][s][p+3][c];
                track.steps[s].trig=trig[t][s];
                for(int c=0;c<8;++c){track.steps[s].filter_locks[c]=fx_locks_[t][s][0][c];track.steps[s].resonator_locks[c]=fx_locks_[t][s][1][c];track.steps[s].amp_locks[c]=fx_locks_[t][s][2][c];}
                for(int c=0;c<8;++c)track.steps[s].source_locks[c]=locks[t][s][c];
                for(int c=0;c<4;++c)track.steps[s].trigger_locks[c]=trigger_locks[t][s][c];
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
    bool input(Command c) {
        if(int(c.kind)<0 || int(c.kind)>19 || c.track<0 || c.track>=track_count || c.step<0 || c.step>=step_count || c.control<0 || c.control>=((c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock)?track_page_count*8:(c.kind==CommandKind::MasterBase||c.kind==CommandKind::MasterLock)?global_page_count*8:8) || c.value<0 || c.value>(c.kind==CommandKind::ToggleMuteMask?65535:c.kind==CommandKind::AssignMachine?machine_count-1:c.kind==CommandKind::SetStep||c.kind==CommandKind::SlideValue?127:c.kind==CommandKind::AccentAmount?15:(c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock)?3:1))return false;
        if((c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock) && c.control>=4)return false;
        unsigned w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
        if(w-r==commands.size()) return false;
        commands[w%commands.size()]=c;write.store(w+1,std::memory_order_release);return true;
    }
    void process_commands() {
        unsigned r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);
        while(r!=w) {
            auto c=commands[r++%commands.size()];
            if(c.kind==CommandKind::PatternTransfer){
                if(transfer_replace_)apply_pattern(transfer_,transfer_part_,transfer_track_);
                capture_pattern(transfer_);transfer_state_.store(2);
            }
            if(c.kind==CommandKind::FxBase||c.kind==CommandKind::FxLock){
                int page=c.control/8,control=c.control%8;
                int& v=c.kind==CommandKind::FxBase?fx_base_[c.track][page][control]:fx_locks_[c.track][c.step][page][control];
                int old=v<0?fx_base_[c.track][page][control]:v;
                v=page==2&&control==4?amp_frequency_step(old,tempo,c.value%2,c.value>=2):std::clamp(old+(c.value%2?1:-1),fx_min(page,control),fx_max(page,control));
                if(c.kind==CommandKind::FxBase){fx_effective_[c.track][page][control]=v;sync_track(c.track);}
            }
            if(c.kind==CommandKind::MasterBase||c.kind==CommandKind::MasterLock){
                int p=c.control/8,k=c.control%8;int& v=c.kind==CommandKind::MasterBase?master_base_[p][k]:master_locks_[c.step][p][k];v=std::clamp((v<0?master_base_[p][k]:v)+(c.value?1:-1),master_min(p,k),master_max(p,k));
                if(c.kind==CommandKind::MasterBase){master_effective_[p][k]=v;master_.controls(master_effective_[0],master_effective_[1]);sends_.controls(master_effective_[2],master_effective_[3],tempo);}
            }
            if(c.kind==CommandKind::ToggleMuteMask)for(int t=0;t<track_count;++t)if(c.value&(1<<t))mute[t]=!mute[t];
            if(c.kind==CommandKind::AssignMachine){
                // All candidate instances are prepared before audio starts.
                int t=c.track;reset_track(t);assignments[t]=c.value;voices[t]=machine_pool[t*machine_count+c.value].get();
                engines[t]->~Engine();new(engines[t].get()) md::Engine(*voices[t],unsigned(t+1));
                for(int c=0;c<8;++c)base[t][c]=machine_defaults[assignments[t]][c];engines[t]->enqueue_base(0,base[t]);
                for(auto& row:locks[t])for(int& v:row)v=-1;
            }
            if(c.kind==CommandKind::Play) {playing=true;step=-1;next=double(frame);}
            if(c.kind==CommandKind::Stop) {for(int t=0;t<track_count;++t)reset_track(t);sends_.reset();master_.reset();playing=false;step=-1;for(int t=0;t<track_count;++t){engines[t]->reset();engines[t]->enqueue_base(0,base[t]);}}
            if(c.kind==CommandKind::SourceBase) {base[c.track][c.control]=std::clamp(int(base[c.track][c.control])+(c.value?1:-1),0,127);engines[c.track]->enqueue_base(engines[c.track]->position(),base[c.track]);}
            if(c.kind==CommandKind::ToggleStep) {trig[c.track][c.step]=!trig[c.track][c.step];if(!trig[c.track][c.step]){for(int& v:locks[c.track][c.step])v=-1;for(int& v:trigger_locks[c.track][c.step])v=-1;for(auto& page:fx_locks_[c.track][c.step])page.fill(-1);}}
            if(c.kind==CommandKind::SetStep) {   // control: 1 = trig on, 0 = off; value: velocity 1..127 (kept as the VEL lock unless it equals the track VEL)
                bool on=c.control!=0&&c.value>0;
                if(!on&&trig[c.track][c.step]){trig[c.track][c.step]=0;for(int& v:locks[c.track][c.step])v=-1;for(int& v:trigger_locks[c.track][c.step])v=-1;for(auto& page:fx_locks_[c.track][c.step])page.fill(-1);}
                if(on){trig[c.track][c.step]=1;trigger_locks[c.track][c.step][1]=c.value==trigger_base[c.track][1]?-1:std::clamp(c.value,0,127);}
            }
            if(c.kind==CommandKind::Flag) {
                auto& a=(c.control==0||c.control==1||c.control==4)?accent_:slide_;
                if(c.control==0||c.control==2)a[0]^=1<<c.step;
                else if(c.control==1||c.control==3){if(!(a[1]>>c.track&1)){a[1]|=1<<c.track;a[2+c.track]=a[0];}a[2+c.track]^=1<<c.step;}
                else if(c.control==4||c.control==5)a[1]&=~(1<<c.track);
            }
            if(c.kind==CommandKind::AccentAmount)accent_amount_=std::clamp(c.value,0,15);
            if(c.kind==CommandKind::SlideValue){
                int* lock=nullptr;int lo=0,hi=127;
                for(int k=0;k<8&&!lock;++k)if(locks[c.track][c.step][k]>=0)lock=&locks[c.track][c.step][k];
                for(int pg=0;pg<track_page_count&&!lock;++pg)for(int k=0;k<8&&!lock;++k)if(fx_locks_[c.track][c.step][pg][k]>=0){lock=&fx_locks_[c.track][c.step][pg][k];lo=fx_min(pg,k);hi=fx_max(pg,k);}
                if(lock)*lock=std::clamp(c.value,lo,hi);
            }
            if(c.kind==CommandKind::SourceLock) {int& v=locks[c.track][c.step][c.control];v=std::clamp((v<0?int(base[c.track][c.control]):v)+(c.value?1:-1),0,127);}
            if(c.kind==CommandKind::Mute) mute[c.track]=!mute[c.track];
            if(c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock){int& v=c.kind==CommandKind::TriggerBase?trigger_base[c.track][c.control]:trigger_locks[c.track][c.step][c.control];v=std::clamp((v<0?trigger_base[c.track][c.control]:v)+(c.value?1:-1),c.control==2?1:0,c.control==3?100:127);}
            if(c.kind==CommandKind::Tempo){tempo=std::clamp(tempo+(c.value?1:-1),30,300);sends_.controls(master_effective_[2],master_effective_[3],tempo);for(int t=0;t<track_count;++t)sync_track(t);}
        }
        read.store(r,std::memory_order_release);
    }
    void render(float* out,unsigned n) {
        process_commands();
        // Sample clock is owned here, independent of browser polling.
        for(unsigned i=0;i<n;++i,++frame) {
            if(playing && double(frame)>=next) {
                step=(step+1)%16;next+=44100.0*60/(tempo*4);
                for(int p=0;p<global_page_count;++p)for(int c=0;c<8;++c)master_effective_[p][c]=master_locks_[step][p][c]<0?master_base_[p][c]:master_locks_[step][p][c];
                master_.controls(master_effective_[0],master_effective_[1]);sends_.controls(master_effective_[2],master_effective_[3],tempo);
                for(int t=0;t<track_count;++t) if(trig[t][step]&&!mute[t]) {
                    int values[4];for(int c=0;c<4;++c)values[c]=trigger_locks[t][step][c]<0?trigger_base[t][c]:trigger_locks[t][step][c];
                    md::Hit h;h.trigger.note=values[0];h.trigger.velocity=std::min(127,values[1]+((step_mask(accent_,t)>>step&1)?accent_amount_*6:0));h.trigger.gate_samples=std::max(1,int(std::lround((44100.0*60/(tempo*4))*values[2]/16)));h.trigger.probability=values[3]; for(int c=0;c<8;++c)if(locks[t][step][c]>=0){h.lock_mask|=1<<c;h.locks[c]=locks[t][step][c];}
                    glide_[t]={};glide_fx_[t]={};
                    if(step_mask(slide_,t)>>step&1){
                        double len=44100.0*60/(tempo*4);
                        for(int c=0;c<8;++c)if(locks[t][step][c]>=0)for(int d=1;d<=16;++d){int k=(step+d)%16;
                            if(trig[t][k]&&locks[t][k][c]>=0){glide_[t][c]={true,locks[t][step][c],locks[t][k][c]-locks[t][step][c],double(frame),double(frame)+d*len};break;}}
                        for(int pg=0;pg<track_page_count;++pg)for(int c=0;c<8;++c)if(fx_locks_[t][step][pg][c]>=0)for(int d=1;d<=16;++d){int k=(step+d)%16;
                            if(trig[t][k]&&fx_locks_[t][k][pg][c]>=0){glide_fx_[t][pg][c]={true,fx_locks_[t][step][pg][c],fx_locks_[t][k][pg][c]-fx_locks_[t][step][pg][c],double(frame),double(frame)+d*len};break;}}
                    }
                    engines[t]->enqueue_hit(engines[t]->position(),h);
                }
            }
            float sum=0,sum_right=0,dl=0,dr=0,rl=0,rr=0,sidechain=0;
            for(int t=0;t<track_count;++t){
                for(int l=0;l<2;++l)lfo_outputs_[t][l]=lfos_[t][l].process();
                if(frame%16==0)update_track(t);
                float v=0;voices[t]->external_note(engines[(t+track_count-1)%track_count]->last_note());unsigned hits=engines[t]->hits();engines[t]->render(&v,1);
                if(engines[t]->hits()!=hits){
                    for(int page=0;page<track_page_count;++page)for(int c=0;c<8;++c)fx_effective_[t][page][c]=step>=0&&fx_locks_[t][step][page][c]>=0?fx_locks_[t][step][page][c]:fx_base_[t][page][c];
                    sync_track(t);for(int l=0;l<2;++l)lfos_[t][l].trigger();update_track(t);effects_[t].trigger(engines[t]->last_note());amps_[t].trigger(engines[t]->gate_remaining());
                }
                v=effects_[t].process_resonator(v);
                v=effects_[t].process_filter(v);
                v=amps_[t].process(inserts_[t].distort(inserts_[t].reduce(v)));
                if(!mute[t]){const auto& values=modulated_[t];float level=values[6][0]/100.f;
                    float left=v*amps_[t].left*level,right=v*amps_[t].right*level;sum+=left;sum_right+=right;
                    dl+=left*values[3][3]/127.f;dr+=right*values[3][3]/127.f;rl+=left*values[3][4]/127.f;rr+=right*values[3][4]/127.f;
                    if(master_effective_[1][5]==t+1)sidechain=(left+right)*.5f*.2f;
                }
            }
            float delay_l,delay_r,reverb_l,reverb_r;sends_.process(dl,dr,rl,rr,delay_l,delay_r,reverb_l,reverb_r);
            sum=(sum+delay_l*master_effective_[0][2]/100.f+reverb_l*master_effective_[0][3]/100.f)*.2f;
            sum_right=(sum_right+delay_r*master_effective_[0][2]/100.f+reverb_r*master_effective_[0][3]/100.f)*.2f;
            master_.process(sum,sum_right,sidechain,master_effective_[1][5]!=0);float volume=master_effective_[0][0]/100.f;
            out[i*2]=std::clamp(sum*volume,-1.0f,1.0f);out[i*2+1]=std::clamp(sum_right*volume,-1.0f,1.0f);
        }
        rendered.fetch_add(n,std::memory_order_relaxed);publish();
    }
};
}
