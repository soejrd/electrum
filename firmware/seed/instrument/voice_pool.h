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
    // Two patterns of sixteen, and some to change sounds with. The large ones are PI voices; past the first ones
    // they live in the slower memory.
    static constexpr unsigned small_count=40,large_count=40,large_fast=12;
    struct Slow { alignas(64) unsigned char room[large_count-large_fast][large_bytes]; };
    struct Sounds {
        std::atomic<Voice*> voice[tracks]{};
        std::atomic<std::uint32_t> source[tracks][2]{};        // eight controls
        std::atomic<std::uint32_t> lock[tracks][steps][2]{};   // 255 = not locked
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
    bool load(unsigned side,const md::InstrumentSnapshot& p){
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
            store(s.source[t],k.source_base);
            for(unsigned i=0;i<steps;++i)store(s.lock[t][i],k.steps[i].source_locks);
        }
        return whole;
    }
    void unload(unsigned side){for(unsigned t=0;t<tracks;++t)put(side,t,nullptr);}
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
        return false;
    }
    void put(unsigned side,unsigned t,Voice* v){
        Voice* const old=sounds[side].voice[t].load(std::memory_order_relaxed);
        sounds[side].voice[t].store(v,std::memory_order_release);
        // The block being played may still use it, and the one after fades it out.
        if(old)old->left=blocks.load(std::memory_order_acquire);
    }
    Voice* build(int id,const int (&source)[8]){
        const bool md_voice=id!=2&&id<md::tr808_first&&id!=md::bohm_index&&md::mono_models[id]<0;
        const std::size_t need=md_voice?header+md::EfmBd::required_bytes(md::machine_names[id]):0;
        if(need>large_bytes||(md_voice&&need==header))return nullptr;
        const bool large=need>small_bytes;
        const unsigned first=large?small_count:0,end=large?small_count+large_count:small_count;
        for(unsigned i=first;i<end;++i){
            Voice& v=voices_[i];
            if(blocks.load(std::memory_order_acquire)-v.left<2||wanted(&v))continue;
            if(v.machine)v.machine->~Machine();
            std::memset(v.room,0,large?large_bytes:small_bytes);
            if(md_voice)v.machine=new(v.room) md::EfmBd(v.room+header,(large?large_bytes:small_bytes)-header,md::machine_names[id]);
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
