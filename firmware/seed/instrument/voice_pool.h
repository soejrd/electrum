// SPDX-License-Identifier: MIT
#pragma once
// Room for the voices, and the sounds of the pattern that plays and of the next one. The main loop builds a
// voice before the audio callback sees it, and uses its room again only when the callback is done with it.
// Nothing is allocated. No hardware access.
#include "../panel-beat/pattern_grid.h"
#include "core/bohm_kick.h"
#include "core/catalog.h"
#include "core/efm_bd.h"
#include "core/fm_stat.h"
#include "core/instrument.h"
#include "core/mono_synth.h"
#include "core/tr808.h"
#include "sounds.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <new>

struct Voice {
    unsigned char* room=nullptr;
    md::Machine* machine=nullptr;
    int id=-1;                      // index in the catalogue
    std::uint32_t left=0;           // blocks played when a pattern last let go of it
};

// The steps of PatternGrid with the machine and SOURCE settings of each track.
struct SoundGrid : PatternGrid {
    static constexpr std::size_t header=64;   // for the adapter object of an MD voice, before the voice itself
    static constexpr std::size_t small_bytes=(std::max({sizeof(md::MonoSynth),sizeof(md::Tr808),sizeof(md::BohmKick),sizeof(md::FmStat),header+1920})+63)/64*64;
    static constexpr std::size_t large_bytes=(header+13008+63)/64*64;   // PI RC, CC and HH on a 64-bit computer
    // Two patterns of sixteen tracks with up to sixteen preset locks, and some to change sounds with. The large ones
    // are for PI voices, and for others when the small ones run out; past the first ones they are in slower memory.
    static constexpr unsigned small_count=40,large_count=76,large_fast=12;
    static_assert(large_count>=2*(tracks+SoundPool::per_pattern)&&small_count+large_count<255);
    struct Slow { alignas(64) unsigned char room[large_count-large_fast][large_bytes]; };
    struct Sounds {
        std::atomic<Voice*> voice[tracks]{};
        std::atomic<std::uint32_t> source[tracks][2]{};        // eight controls
        std::atomic<std::uint32_t> lock[tracks][steps][2]{};   // 255 = not locked
        std::atomic<std::uint32_t> fx[tracks][2]{};            // the FX page, and what a step has instead
        std::atomic<std::uint32_t> fx_lock[tracks][steps][2]{};
        std::atomic<std::uint8_t> guest[tracks][steps]{};     // a preset lock with another machine: its voice, from 1
    } sounds[2];
    std::atomic<std::uint32_t> blocks{0};                      // counted by the audio callback after each block

    explicit SoundGrid(Slow& slow){
        static_assert(sizeof(md::EfmBd)<=header);
        for(unsigned i=0;i<small_count;++i)voices_[i].room=small_[i];
        for(unsigned i=0;i<large_count;++i)voices_[small_count+i].room=i<large_fast?large_[i]:slow.room[i-large_fast];
        for(auto& v:voices_)v.left=0u-2u;
    }
    unsigned live_side() const {return live.load(std::memory_order_acquire);}
    // Main loop. False when a voice has to wait until the callback lets go of another; then call it again.
    // The pool has the sounds of the preset locks.
    bool load(unsigned side,const md::InstrumentSnapshot& p,const SoundPool* pool=nullptr){
        bool whole=true;
        for(unsigned t=0;t<tracks;++t){
            const auto& k=p.tracks[t];
            Voice* const now=sounds[side].voice[t].load(std::memory_order_relaxed);
            if(!now||now->id!=k.machine){
                Voice* v=sounds[side^1u].voice[t].load(std::memory_order_relaxed);   // the same machine sounds on
                if(!v||v->id!=k.machine)v=build(k.machine,k.source_base);
                if(!v){whole=false;continue;}
                put(side,t,v);
            }
            auto& s=sounds[side];
            store(s.source[t],k.source_base);store(s.fx[t],k.extra_base[0]);
            for(unsigned i=0;i<steps;++i){
                const auto& step=k.steps[i];
                const PackedSound* const sound=pool?pool->get(step.sound):nullptr;
                if(!sound){store(s.lock[t][i],step.source_locks);store(s.fx_lock[t][i],step.extra_locks[0]);invite(side,t,i,nullptr);continue;}
                int all[8];for(int c=0;c<8;++c)all[c]=step.source_locks[c]<0?sound->value[0][c]:step.source_locks[c];
                const int machine=machine_of(sound->machine);
                Voice* v=nullptr;
                if(machine!=k.machine){
                    v=find(t,machine);
                    if(!v)v=build(machine,all);
                    if(!v){whole=false;continue;}
                }
                store(s.lock[t][i],all);
                for(int c=0;c<8;++c)all[c]=step.extra_locks[0][c]<0?sound->value[4][c]:step.extra_locks[0][c];
                store(s.fx_lock[t][i],all);invite(side,t,i,v);
            }
        }
        return whole;
    }
    void unload(unsigned side){for(unsigned t=0;t<tracks;++t){put(side,t,nullptr);for(unsigned i=0;i<steps;++i)invite(side,t,i,nullptr);}}
    // The voice for a hit, and whether a voice that rings still belongs to the track.
    Voice* at(unsigned side,unsigned t,unsigned step){
        const unsigned n=sounds[side].guest[t][step].load(std::memory_order_acquire);
        return n?&voices_[n-1]:sounds[side].voice[t].load(std::memory_order_acquire);
    }
    bool guest(unsigned side,unsigned t,const Voice* v) const {
        for(const auto& g:sounds[side].guest[t])if(const unsigned n=g.load(std::memory_order_acquire);n&&&voices_[n-1]==v)return true;
        return false;
    }
    // Main loop, for tests: voices no pattern uses.
    unsigned spare() const {unsigned n=0;for(const auto& v:voices_)n+=!wanted(&v);return n;}
private:
    alignas(64) unsigned char small_[small_count][small_bytes],large_[large_fast][large_bytes];
    Voice voices_[small_count+large_count];

    static void store(std::atomic<std::uint32_t> (&to)[2],const int (&from)[8]){
        std::uint8_t b[8];for(int c=0;c<8;++c)b[c]=from[c]<0?255:std::uint8_t(std::min(from[c],127));
        std::uint32_t w[2];std::memcpy(w,b,8);
        for(int i=0;i<2;++i)to[i].store(w[i],std::memory_order_relaxed);
    }
    bool wanted(const Voice* v) const {
        for(const auto& s:sounds)for(const auto& x:s.voice)if(x.load(std::memory_order_relaxed)==v)return true;
        const unsigned n=unsigned(v-voices_)+1;
        for(const auto& s:sounds)for(const auto& t:s.guest)for(const auto& g:t)if(g.load(std::memory_order_relaxed)==n)return true;
        return false;
    }
    void put(unsigned side,unsigned t,Voice* v){
        Voice* const old=sounds[side].voice[t].load(std::memory_order_relaxed);
        sounds[side].voice[t].store(v,std::memory_order_release);
        // The block being played may still use it, and the one after fades it out.
        if(old)old->left=blocks.load(std::memory_order_acquire);
    }
    void invite(unsigned side,unsigned t,unsigned step,const Voice* v){
        auto& g=sounds[side].guest[t][step];
        const unsigned old=g.load(std::memory_order_relaxed),n=v?unsigned(v-voices_)+1:0;
        if(old==n)return;
        g.store(std::uint8_t(n),std::memory_order_release);
        if(old)voices_[old-1].left=blocks.load(std::memory_order_acquire);
    }
    // A track sounds one voice at a time, so its preset locks share one per machine, in both patterns.
    Voice* find(unsigned t,int id){
        for(auto& s:sounds){
            for(const auto& g:s.guest[t])if(const unsigned n=g.load(std::memory_order_relaxed);n&&voices_[n-1].id==id)return &voices_[n-1];
            Voice* const v=s.voice[t].load(std::memory_order_relaxed);
            if(v&&v->id==id)return v;
        }
        return nullptr;
    }
    Voice* build(int id,const int (&source)[8]){
        const bool md_voice=id!=2&&id<md::tr808_first&&id!=md::bohm_index&&md::mono_models[id]<0;
        const std::size_t need=md_voice?header+md::EfmBd::required_bytes(md::machine_names[id]):0;
        if(need>large_bytes||(md_voice&&need==header))return nullptr;
        const bool large=need>small_bytes;
        for(unsigned i=large?small_count:0;i<small_count+large_count;++i){
            const std::size_t room=i<small_count?small_bytes:large_bytes;
            Voice& v=voices_[i];
            if(blocks.load(std::memory_order_acquire)-v.left<2||wanted(&v))continue;
            if(v.machine)v.machine->~Machine();
            std::memset(v.room,0,room);
            if(md_voice)v.machine=new(v.room) md::EfmBd(v.room+header,room-header,md::machine_names[id]);
            else if(id==2)v.machine=new(v.room) md::FmStat;
            else if(id==md::bohm_index)v.machine=new(v.room) md::BohmKick;
            else if(id>=md::tr808_first)v.machine=new(v.room) md::Tr808(id-md::tr808_first);
            else v.machine=new(v.room) md::MonoSynth(md::mono_models[id]);
            v.id=id;
            v.machine->reset();
            md::Controls base;for(int c=0;c<8;++c)base[c]=std::uint8_t(std::clamp(source[c],0,127));
            v.machine->set_base(base);
            return &v;
        }
        return nullptr;
    }
};
