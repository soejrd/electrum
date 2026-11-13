// SPDX-License-Identifier: MIT
#pragma once
#include "efm_bd.h"
#include "fm_stat.h"
#include "catalog.h"
#include "mono_synth.h"
#include <array>
#include <atomic>
#include <algorithm>
#include <vector>
#include <memory>
#include <cmath>
#include <cstring>
namespace md {
constexpr int track_count = 16, step_count = 16;
enum class CommandKind { Play, Stop, SourceBase, ToggleStep, SourceLock, Mute, Tempo, TriggerBase, TriggerLock, AssignMachine, ToggleMuteMask };
struct Command { CommandKind kind; int track=0, step=0, control=0, value=0; };
struct StepSnapshot { int trig; int source_locks[8]; int trigger_locks[4]; };
struct TrackSnapshot { int muted; int machine; int source_base[8]; int trigger_base[4]; StepSnapshot steps[step_count]; };
struct InstrumentSnapshot { int playing, step, tempo; TrackSnapshot tracks[track_count]; };
static_assert(sizeof(InstrumentSnapshot) % sizeof(int) == 0);

class Instrument {
private:
    std::array<std::vector<std::max_align_t>,track_count*machine_count> memory;
    std::array<std::unique_ptr<md::Machine>,track_count*machine_count> machine_pool;
    int assignments[track_count]{0,1,2};
    std::array<md::Machine*,track_count> voices;
    std::array<std::unique_ptr<md::Engine>,track_count> engines;
    md::Controls base[track_count];
    int trigger_base[track_count][4]{{60,127,16,100},{60,127,16,100},{48,127,16,100}};
    int trigger_locks[track_count][16][4];
    int trig[track_count][16]{}, locks[track_count][16][8], mute[track_count]{};
    std::array<std::atomic<int>, sizeof(InstrumentSnapshot)/sizeof(int)> state{};
    std::array<Command,256> commands{};
    std::atomic<unsigned> read{0}, write{0};
    std::atomic<unsigned long long> rendered{0};
    std::atomic<unsigned> version{0};
    bool playing=false; int step=-1, tempo=120;
    double next=0; unsigned long long frame=0;
public:
    unsigned long long frames() const {return rendered.load();}
    Instrument() {
        for(int t=0;t<track_count;++t) {
            if(t>=3){trigger_base[t][0]=60;trigger_base[t][1]=127;trigger_base[t][2]=16;trigger_base[t][3]=100;}
            for(int m=0;m<machine_count;++m){
                if(m==2)machine_pool[t*machine_count+m]=std::make_unique<md::FmStat>();
                else if(mono_models[m]>=0)machine_pool[t*machine_count+m]=std::make_unique<md::MonoSynth>(mono_models[m]);
                else {const char* name=machine_names[m];auto& storage=memory[t*machine_count+m];storage.resize((md::EfmBd::required_bytes(name)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));machine_pool[t*machine_count+m]=std::make_unique<md::EfmBd>(storage.data(),storage.size()*sizeof(std::max_align_t),name);}
            }
            voices[t]=machine_pool[t*machine_count+assignments[t]].get();
            engines[t]=std::make_unique<md::Engine>(*voices[t],unsigned(t+1));base[t].fill(64);
            for(int s=0;s<16;++s) { trig[t][s]= t>=3?0:t ? (t==2 ? (s==2 || s==6 || s==10 || s==14) : (s==4 || s==12)) : s%4==0; for(int c=0;c<8;++c) locks[t][s][c]=-1; for(int c=0;c<4;++c)trigger_locks[t][s][c]=-1; }
        }
        publish();
    }
    void publish() {
        version.fetch_add(1);
        InstrumentSnapshot snapshot{};
        snapshot.playing=playing; snapshot.step=step; snapshot.tempo=tempo;
        for(int t=0;t<track_count;++t) {
            auto& track=snapshot.tracks[t];track.muted=mute[t];track.machine=assignments[t];
            for(int c=0;c<8;++c)track.source_base[c]=base[t][c];
            for(int c=0;c<4;++c)track.trigger_base[c]=trigger_base[t][c];
            for(int s=0;s<step_count;++s) {
                track.steps[s].trig=trig[t][s];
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
        if(int(c.kind)<0 || int(c.kind)>10 || c.track<0 || c.track>=track_count || c.step<0 || c.step>=step_count || c.control<0 || c.control>=8 || c.value<0 || c.value>(c.kind==CommandKind::ToggleMuteMask?65535:c.kind==CommandKind::AssignMachine?machine_count-1:1))return false;
        if((c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock) && c.control>=4)return false;
        unsigned w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
        if(w-r==commands.size()) return false;
        commands[w%commands.size()]=c;write.store(w+1,std::memory_order_release);return true;
    }
    void process_commands() {
        unsigned r=read.load(std::memory_order_relaxed),w=write.load(std::memory_order_acquire);
        while(r!=w) {
            auto c=commands[r++%commands.size()];
            if(c.kind==CommandKind::ToggleMuteMask)for(int t=0;t<track_count;++t)if(c.value&(1<<t))mute[t]=!mute[t];
            if(c.kind==CommandKind::AssignMachine){
                // All candidate instances are prepared before audio starts.
                int t=c.track;assignments[t]=c.value;voices[t]=machine_pool[t*machine_count+c.value].get();
                engines[t]->~Engine();new(engines[t].get()) md::Engine(*voices[t],unsigned(t+1));
                base[t].fill(64);engines[t]->enqueue_base(0,base[t]);
                for(auto& row:locks[t])for(int& v:row)v=-1;
            }
            if(c.kind==CommandKind::Play) {playing=true;step=-1;next=double(frame);}
            if(c.kind==CommandKind::Stop) {playing=false;step=-1;for(int t=0;t<track_count;++t){engines[t]->reset();engines[t]->enqueue_base(0,base[t]);}}
            if(c.kind==CommandKind::SourceBase) {base[c.track][c.control]=std::clamp(int(base[c.track][c.control])+(c.value?1:-1),0,127);engines[c.track]->enqueue_base(engines[c.track]->position(),base[c.track]);}
            if(c.kind==CommandKind::ToggleStep) {trig[c.track][c.step]=!trig[c.track][c.step];if(!trig[c.track][c.step]){for(int& v:locks[c.track][c.step])v=-1;for(int& v:trigger_locks[c.track][c.step])v=-1;}}
            if(c.kind==CommandKind::SourceLock) {int& v=locks[c.track][c.step][c.control];v=std::clamp((v<0?int(base[c.track][c.control]):v)+(c.value?1:-1),0,127);}
            if(c.kind==CommandKind::Mute) mute[c.track]=!mute[c.track];
            if(c.kind==CommandKind::TriggerBase || c.kind==CommandKind::TriggerLock){int& v=c.kind==CommandKind::TriggerBase?trigger_base[c.track][c.control]:trigger_locks[c.track][c.step][c.control];v=std::clamp((v<0?trigger_base[c.track][c.control]:v)+(c.value?1:-1),c.control==2?1:0,c.control==3?100:127);}
            if(c.kind==CommandKind::Tempo) tempo=std::clamp(tempo+(c.value?1:-1),30,300);
        }
        read.store(r,std::memory_order_release);
    }
    void render(float* out,unsigned n) {
        process_commands();
        // Sample clock is owned here, independent of browser polling.
        for(unsigned i=0;i<n;++i,++frame) {
            if(playing && double(frame)>=next) {
                step=(step+1)%16;next+=44100.0*60/(tempo*4);
                for(int t=0;t<track_count;++t) if(trig[t][step]&&!mute[t]) {
                    int values[4];for(int c=0;c<4;++c)values[c]=trigger_locks[t][step][c]<0?trigger_base[t][c]:trigger_locks[t][step][c];
                    md::Hit h;h.trigger.note=values[0];h.trigger.velocity=values[1];h.trigger.gate_samples=std::max(1,int(std::lround((44100.0*60/(tempo*4))*values[2]/16)));h.trigger.probability=values[3]; for(int c=0;c<8;++c)if(locks[t][step][c]>=0){h.lock_mask|=1<<c;h.locks[c]=locks[t][step][c];}
                    engines[t]->enqueue_hit(engines[t]->position(),h);
                }
            }
            float sum=0;
            for(int t=0;t<track_count;++t){float v=0;voices[t]->external_note(engines[(t+track_count-1)%track_count]->last_note());engines[t]->render(&v,1);if(!mute[t])sum+=v;}
            out[i*2]=out[i*2+1]=std::clamp(sum*.20f,-1.0f,1.0f);
        }
        rendered.fetch_add(n,std::memory_order_relaxed);publish();
    }
};
}
