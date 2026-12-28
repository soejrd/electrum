// SPDX-License-Identifier: MIT
#pragma once
// Room for the voices, and the sounds of the pattern that plays and of the next one. The main loop builds a
// voice before the audio callback sees it, and uses its room again only when the callback is done with it.
// Nothing is allocated. No hardware access.
#include "../panel-beat/pattern_grid.h"
#include "core/bohm_kick.h"
#include "core/catalog.h"
#include "core/efm_bd.h"
#include "core/fine_controls.h"
#include "core/fm_stat.h"
#include "core/instrument.h"
#include "core/mono_synth.h"
#include "core/track_fx.h"
#include "core/punch_fx.h"
#include "core/tr808.h"
#include "core/trigger_params.h"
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

// The timing of a pattern in whole words, so that the callback reads it while the main loop changes it.
class SharedTiming {
public:
    void write(const md::Timing& t){
        std::uint8_t b[40]={std::uint8_t(t.per_track),std::uint8_t(t.length),std::uint8_t(t.speed),std::uint8_t(t.swing),
            std::uint8_t(t.change),std::uint8_t(t.change>>8),std::uint8_t(t.reset),std::uint8_t(t.reset>>8)};
        for(int i=0;i<16;++i){b[8+i]=std::uint8_t(t.track_length[i]);b[24+i]=std::uint8_t(t.track_speed[i]);}
        std::uint32_t w[10];std::memcpy(w,b,40);
        for(int i=0;i<10;++i)word_[i].store(w[i],std::memory_order_relaxed);
    }
    // False when it is still what `seen` holds.
    bool read(md::Timing& t,std::uint32_t (&seen)[10]) const {
        bool same=true;
        for(int i=0;i<10;++i){const std::uint32_t w=word_[i].load(std::memory_order_relaxed);same&=w==seen[i];seen[i]=w;}
        if(same)return false;
        std::uint8_t b[40];std::memcpy(b,seen,40);
        t.per_track=b[0];t.length=b[1];t.speed=b[2];t.swing=b[3];t.change=b[4]|b[5]<<8;t.reset=b[6]|b[7]<<8;
        for(int i=0;i<16;++i){t.track_length[i]=b[8+i];t.track_speed[i]=b[24+i];}
        return true;
    }
private:
    std::atomic<std::uint32_t> word_[10]{};
};

// The steps with the machine and SOURCE settings of each track.
struct SoundGrid : StepGrid<md::max_steps> {
    static constexpr std::size_t header=64;   // for the adapter object of an MD voice, before the voice itself
    static constexpr std::size_t small_bytes=(std::max({sizeof(md::MonoSynth),sizeof(md::Tr808),sizeof(md::BohmKick),sizeof(md::FmStat),header+1920})+63)/64*64;
    static constexpr std::size_t large_bytes=(header+13008+63)/64*64;   // PI RC, CC and HH on a 64-bit computer
    // Two patterns of sixteen tracks with up to sixteen different preset locks, and some to change sounds with. The large ones
    // are for PI voices, and for others when the small ones run out; past the first ones they are in slower memory. The first two are apart, in the fastest.
    static constexpr unsigned small_count=40,large_count=76,large_fast=10,large_first=2;
    static_assert(large_count>=2*(tracks+SoundPool::per_pattern)&&small_count+large_count<255);
    static constexpr unsigned pages=md::track_page_count;     // FILTER RESONATOR AMP FX LFO1 LFO2 LEVEL
    struct Locks {   // in the slower memory: only hits read them. Not set here, that memory starts later
        std::atomic<std::uint32_t> source[tracks][steps][2],trigger[tracks][steps][2],page[tracks][steps][pages][2],master[steps][md::global_page_count][2];   // four values each, 255 = not locked
        std::atomic<std::uint32_t> source_fine[tracks][steps][2],page_fine[tracks][steps][pages][2],master_fine[steps][md::global_page_count][2];   // hundredths of those locks
        std::atomic<std::uint8_t> has[tracks][steps];         // one bit for each page that has a lock on this step
        std::atomic<std::uint8_t> fine[tracks][steps];        // one bit for each page with hundredths in its locks, the highest for SOURCE; without them nothing more is read
        std::atomic<std::uint8_t> guest[tracks][steps];       // a preset lock with another machine: its voice, from 1
    };
    struct Slow { alignas(64) unsigned char room[large_count-large_fast][large_bytes]; Locks locks[2]; alignas(64) float line[tracks][md::TrackFx::line_floats]; float punch[md::PunchFx::floats]; };
    struct Fast { alignas(64) unsigned char room[large_first][large_bytes]; alignas(64) unsigned char filter[tracks][(sizeof(md::TrackFx)+63)/64*64]; };
    struct Sounds {
        std::atomic<Voice*> voice[tracks]{};
        std::atomic<std::uint32_t> source[tracks][2]{};        // eight controls
        std::atomic<std::uint32_t> fine[tracks][2]{};          // hundredths on top of them
        std::atomic<std::uint32_t> page[tracks][pages][2]{};   // the other pages
        std::atomic<std::uint32_t> page_fine[tracks][pages][2]{};
        std::atomic<std::uint8_t> fine_pages[tracks]{};        // which of those pages have any
        std::atomic<std::uint32_t> master[md::global_page_count][2]{},master_fine[md::global_page_count][2]{};
        std::atomic<std::uint32_t> trigger[tracks][2]{};       // the TRIGGER page; VEL is in the grid
        SharedTiming timing;
        std::atomic<std::uint32_t> version{0};                 // counts changes of the values above and of the shared locks
    } sounds[2];
    Locks (&locks)[2];
    std::atomic<std::uint16_t> punch{0};                      // the punch-in effects whose keys are held, md::PunchFx::Key
    std::atomic<std::uint16_t> played{0};                     // LIVE RECORDING: tracks whose key was just pressed; the player takes them
    // What it made of them: track, step << 8, MICR << 16, side << 24. Read by the main loop up to `taken`.
    static constexpr unsigned take_count=32;
    std::atomic<std::uint32_t> take[take_count]{},taken{0};
    std::atomic<bool> fill{false};                             // FILL is held
    std::atomic<std::uint32_t> blocks{0};                      // counted by the audio callback after each block

    SoundGrid(Slow& slow,Fast& fast):locks(slow.locks){
        static_assert(sizeof(md::EfmBd)<=header);
        for(unsigned i=0;i<small_count;++i)voices_[i].room=small_[i];
        for(unsigned i=0;i<large_count;++i)voices_[small_count+i].room=i<large_first?fast.room[i]:i<large_fast?large_[i-large_first]:slow.room[i-large_fast];
        for(auto& v:voices_)v.left=0u-2u;
        int plain[8];std::copy_n(md::trigger_defaults.begin(),8,plain);
        for(auto& s:sounds){
            for(auto& t:s.trigger)store(t,plain);
            for(auto& t:s.page)for(unsigned g=0;g<pages;++g){int v[8];std::copy_n(md::track_defaults[g].begin(),8,v);store(t[g],v);}
            for(unsigned g=0;g<md::global_page_count;++g){int v[8];std::copy_n(md::master_page_defaults[g].begin(),8,v);store(s.master[g],v);}
        }
        for(auto& l:locks)for(unsigned t=0;t<tracks;++t)for(unsigned i=0;i<steps;++i){
            for(int w=0;w<2;++w){l.trigger[t][i][w].store(~0u,std::memory_order_relaxed);l.source[t][i][w].store(~0u,std::memory_order_relaxed);for(auto& g:l.page[t][i])g[w].store(~0u,std::memory_order_relaxed);}
            for(int w=0;w<2;++w){l.source_fine[t][i][w].store(0,std::memory_order_relaxed);for(auto& g:l.page_fine[t][i])g[w].store(0,std::memory_order_relaxed);if(!t)for(auto& g:l.master_fine[i])g[w].store(0,std::memory_order_relaxed);}
            l.has[t][i].store(0,std::memory_order_relaxed);l.fine[t][i].store(0,std::memory_order_relaxed);l.guest[t][i].store(0,std::memory_order_relaxed);
        }
    }
    // A page of the snapshot by its number here.
    template<class Track> static auto* base_of(Track& k,unsigned page){
        switch(page){case 0:return &k.filter_base[0];case 1:return &k.resonator_base[0];case 2:return &k.amp_base[0];default:return &k.extra_base[page-3][0];}
    }
    template<class Step> static auto* lock_of(Step& s,unsigned page){
        switch(page){case 0:return &s.filter_locks[0];case 1:return &s.resonator_locks[0];case 2:return &s.amp_locks[0];default:return &s.extra_locks[page-3][0];}
    }
    // The Machinedrum's own machines.
    static bool is_md_voice(int id){return id!=2&&id<md::tr808_first&&id!=md::bohm_index&&md::mono_models[id]<0;}
    unsigned live_side() const {return live.load(std::memory_order_acquire);}
    // Main loop. False when a voice has to wait until the callback lets go of another; then call it again.
    // The pool has the sounds of the preset locks.
    bool load(unsigned side,const md::InstrumentSnapshot& p,const SoundPool* pool=nullptr){
        bool whole=true;
        shared(side,p);for(unsigned i=0;i<steps;++i)shared(side,p,i);
        for(unsigned t=0;t<tracks;++t){
            const auto& k=p.tracks[t];
            Voice* const now=sounds[side].voice[t].load(std::memory_order_relaxed);
            if(!now||now->id!=k.machine){
                Voice* v=sounds[side^1u].voice[t].load(std::memory_order_relaxed);   // the same machine sounds on
                if(!v||v->id!=k.machine)v=build(k.machine,k.source_base);
                if(!v){whole=false;continue;}
                put(side,t,v);
            }
            values(side,t,k);
            for(unsigned i=0;i<steps;++i)whole&=step(side,t,i,k,pool);
        }
        changed(side);
        return whole;
    }
    // The parts of load(), for one value that was turned: far less to write than a pattern. Then changed(). Not while load() waits for a voice.
    void values(unsigned side,unsigned t,const md::TrackSnapshot& k){
        auto& s=sounds[side];unsigned some=0;
        store(s.source[t],k.source_base);store(s.fine[t],k.source_fine);
        for(unsigned g=0;g<pages;++g){store(s.page[t][g],base_of(k,g));store(s.page_fine[t][g],k.page_fine[g]);some|=unsigned(any(k.page_fine[g]))<<g;}
        s.fine_pages[t].store(std::uint8_t(some),std::memory_order_relaxed);store(s.trigger[t],k.trigger_base);
    }
    void shared(unsigned side,const md::InstrumentSnapshot& p){for(unsigned g=0;g<md::global_page_count;++g){store(sounds[side].master[g],p.master_base[g]);store(sounds[side].master_fine[g],p.master_fine[g]);}}
    void shared(unsigned side,const md::InstrumentSnapshot& p,unsigned i){for(unsigned g=0;g<md::global_page_count;++g){store(locks[side].master[i][g],p.master_locks[i][g]);store(locks[side].master_fine[i][g],p.master_lock_fine[i][g]);}}
    bool step(unsigned side,unsigned t,unsigned i,const md::TrackSnapshot& k,const SoundPool* pool){
        auto& own=locks[side];const auto& step=k.steps[i];
        store(own.trigger[t][i],step.trigger_locks);
        const PackedSound* const sound=pool?pool->get(step.sound):nullptr;
        std::uint8_t has=sound?(1<<(pages-1))-1:0,fine=0;
        for(unsigned g=0;g<pages;++g){
            int v[8],f[8]{};const auto* const l=lock_of(step,g);
            for(int c=0;c<8;++c){
                const bool from=l[c]<0&&sound&&g<pages-1;
                v[c]=from?sound->value[1+g][c]:l[c];f[c]=from?sound->fine[1+g][c]:step.page_lock_fine[g][c];
                if(v[c]>=0)has|=std::uint8_t(1<<g);
                if(f[c])fine|=std::uint8_t(1<<g);
            }
            store(own.page[t][i][g],v);if(fine>>g&1)store(own.page_fine[t][i][g],f);
        }
        own.has[t][i].store(has,std::memory_order_relaxed);
        int all[8],part[8];
        for(int c=0;c<8;++c){const bool from=step.source_locks[c]<0&&sound;all[c]=from?sound->value[0][c]:step.source_locks[c];part[c]=from?sound->fine[0][c]:step.source_lock_fine[c];}
        if(any(part)){fine|=128;store(own.source_fine[t][i],part);}
        own.fine[t][i].store(fine,std::memory_order_relaxed);
        Voice* v=nullptr;
        if(sound)if(const int machine=machine_of(sound->machine);machine!=k.machine){
            v=find(t,machine);
            if(!v)v=build(machine,all);
            if(!v)return false;
        }
        store(own.source[t][i],all);invite(side,t,i,v);
        return true;
    }
    void changed(unsigned side){sounds[side].version.fetch_add(1,std::memory_order_release);}
    void unload(unsigned side){for(unsigned t=0;t<tracks;++t){put(side,t,nullptr);for(unsigned i=0;i<steps;++i)invite(side,t,i,nullptr);}}
    // The voice for a hit, and whether a voice that rings still belongs to the track.
    Voice* at(unsigned side,unsigned t,unsigned step){
        const unsigned n=locks[side].guest[t][step].load(std::memory_order_acquire);
        return n?&voices_[n-1]:sounds[side].voice[t].load(std::memory_order_acquire);
    }
    bool guest(unsigned side,unsigned t,const Voice* v) const {
        if(guests_[side][t].load(std::memory_order_acquire)==0)return false;
        for(const auto& g:locks[side].guest[t])if(const unsigned n=g.load(std::memory_order_acquire);n&&&voices_[n-1]==v)return true;
        return false;
    }
    // Main loop, for tests: voices no pattern uses.
    unsigned spare() const {unsigned n=0;for(const auto& v:voices_)n+=!wanted(&v);return n;}
private:
    alignas(64) unsigned char small_[small_count][small_bytes],large_[large_fast-large_first][large_bytes];
    Voice voices_[small_count+large_count];
    std::atomic<std::uint8_t> guests_[2][tracks]{};           // how many steps have a guest: most often none, and then nothing has to look

    template<class Value> static bool any(const Value (&v)[8]){for(int c=0;c<8;++c)if(v[c])return true;return false;}
    template<class Value> static void store(std::atomic<std::uint32_t> (&to)[2],const Value* from){
        std::uint8_t b[8];for(int c=0;c<8;++c)b[c]=from[c]<0?255:std::uint8_t(std::min<int>(from[c],254));
        std::uint32_t w[2];std::memcpy(w,b,8);
        for(int i=0;i<2;++i)to[i].store(w[i],std::memory_order_relaxed);
    }
    bool wanted(const Voice* v) const {
        for(const auto& s:sounds)for(const auto& x:s.voice)if(x.load(std::memory_order_relaxed)==v)return true;
        const unsigned n=unsigned(v-voices_)+1;
        for(unsigned s=0;s<2;++s)for(unsigned t=0;t<tracks;++t)if(guests_[s][t].load(std::memory_order_relaxed))for(const auto& g:locks[s].guest[t])if(g.load(std::memory_order_relaxed)==n)return true;
        return false;
    }
    void put(unsigned side,unsigned t,Voice* v){
        Voice* const old=sounds[side].voice[t].load(std::memory_order_relaxed);
        sounds[side].voice[t].store(v,std::memory_order_release);
        // The block being played may still use it, and the one after fades it out.
        if(old)old->left=blocks.load(std::memory_order_acquire);
    }
    void invite(unsigned side,unsigned t,unsigned step,const Voice* v){
        auto& g=locks[side].guest[t][step];
        const unsigned old=g.load(std::memory_order_relaxed),n=v?unsigned(v-voices_)+1:0;
        if(old==n)return;
        auto& count=guests_[side][t];
        if(!old)count.store(std::uint8_t(count.load(std::memory_order_relaxed)+1),std::memory_order_release);
        else if(!n)count.store(std::uint8_t(count.load(std::memory_order_relaxed)-1),std::memory_order_release);
        g.store(std::uint8_t(n),std::memory_order_release);
        if(old)voices_[old-1].left=blocks.load(std::memory_order_acquire);
    }
    // A track sounds one voice at a time, so its preset locks share one per machine, in both patterns.
    Voice* find(unsigned t,int id){
        for(unsigned side=0;side<2;++side){
            auto& s=sounds[side];
            if(guests_[side][t].load(std::memory_order_relaxed))for(const auto& g:locks[side].guest[t])if(const unsigned n=g.load(std::memory_order_relaxed);n&&voices_[n-1].id==id)return &voices_[n-1];
            Voice* const v=s.voice[t].load(std::memory_order_relaxed);
            if(v&&v->id==id)return v;
        }
        return nullptr;
    }
    Voice* build(int id,const int (&source)[8]){
        const bool md_voice=is_md_voice(id);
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
