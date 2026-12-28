// SPDX-License-Identifier: MIT
#pragma once
// Sounds outside a pattern: library presets, library kits and the preset locks of the project. Bytes only, so that
// they go to the flash as they are. Main loop only, no hardware access.
#include "core/project.h"
#include <cstdint>
#include <cstring>

struct PackedSound {
    char name[md::title_length];         // padded with zeros
    std::uint8_t machine;                // its lasting id, not its place in the catalogue
    std::uint8_t value[7][8];            // SYNTH, FILTER, RESONATOR, AMP, FX, LFO 1, LFO 2
    std::uint8_t fine[7][8];             // their hundredths. Last: records without them end before it
};
struct PackedKit {
    char name[md::title_length];
    struct { std::uint8_t machine,value[8][8]; } track[md::track_count];   // the eighth page is the mixer
    std::uint8_t master[md::global_page_count][8];
    std::uint8_t fine[md::track_count][8][8],master_fine[md::global_page_count][8];   // last, as above
};
inline constexpr unsigned whole_sound=69,whole_kit=12+16*65+8*md::global_page_count;     // bytes without the hundredths
static_assert(sizeof(PackedSound)==whole_sound+56&&sizeof(PackedKit)==whole_kit+16*64+8*md::global_page_count);

int machine_of(unsigned id);             // index in the catalogue; 0 when this firmware does not have it
unsigned id_of(int machine);
void pack(const md::TrackSnapshot&,PackedSound&);
void unpack(const PackedSound&,md::TrackSnapshot&);   // not the level, the TRIGGER page or the steps
void pack(const md::InstrumentSnapshot&,PackedKit&);
void unpack(const PackedKit&,md::InstrumentSnapshot&);

// The project's pool: the sound of every preset lock, once. A step holds its number here, 0 = no preset lock.
// A pattern has at most `per_pattern` different ones, so after a sweep there is always room to load another.
class SoundPool {
public:
    static constexpr unsigned per_pattern=16,size=2*md::project_patterns*per_pattern+1024;
    void clear(){top_=0;std::memset(used_,0,sizeof used_);}
    const PackedSound* get(int n) const {return n>0&&unsigned(n)<=top_&&used_[n-1]?&item_[n-1]:nullptr;}
    int add(const PackedSound& s){       // 0 = full
        unsigned free=top_;
        for(unsigned i=0;i<top_;++i){
            if(!used_[i])free=i<free?i:free;
            else if(!std::memcmp(&item_[i],&s,sizeof s))return int(i)+1;
        }
        if(free==size)return 0;
        if(free==top_)++top_;
        item_[free]=s;used_[free]=1;return int(free)+1;
    }
    unsigned room() const {unsigned n=size-top_;for(unsigned i=0;i<top_;++i)n+=!used_[i];return n;}
    // Forgets every sound that no pattern still names: sweep(), then keep() for each one in use.
    void sweep(){std::memset(used_,0,sizeof used_);}
    void keep(const md::InstrumentSnapshot& p){
        for(const auto& t:p.tracks)for(const auto& s:t.steps)if(s.sound>0&&unsigned(s.sound)<=top_)used_[s.sound-1]=1;
    }
private:
    PackedSound item_[size];
    std::uint8_t used_[size];
    unsigned top_=0;
};
