// SPDX-License-Identifier: MIT
#pragma once
// Projects in the Seed's flash. No hardware access: the desktop test runs the same class on a pretend chip.
//
// The space is divided into 4 KB sectors. A pattern record fills one sector, and so does the root of a
// project, which names the sectors of its patterns. Saving writes the changed patterns to free sectors and
// then one new root with a higher number; until that root is complete the earlier one counts, so a save that
// loses power leaves the project as it was. A sector is free when no current root names it. Projects share
// equal patterns. The preset and kit libraries are kept like two more projects, with pages of entries for patterns.
// Main loop only.
#include "core/instrument.h"
#include "core/project.h"
#include "sounds.h"
#include <cstddef>
#include <cstdint>

struct FlashPort {
    virtual const std::uint8_t* at(std::uint32_t offset)=0;                              // what the flash holds now
    virtual bool erase(std::uint32_t offset)=0;                                          // one sector, to 0xFF
    virtual bool program(std::uint32_t offset,const std::uint8_t* data,std::uint32_t size)=0;   // clears bits only
    virtual void begin(){}                                                               // before the first write: the sound stops
    virtual void end(){}
protected:
    ~FlashPort()=default;
};

class ProjectStore {
public:
    static constexpr unsigned sector_bytes=4096,sectors=768,slots=md::project_slots,patterns=md::project_patterns;   // 3 MB
    enum Library { Presets, Kits, libraries };
    static constexpr std::uint16_t none=0xFFFF;   // a pattern that is not stored: an empty one
    struct Root {
        std::uint32_t magic,check;                // check: CRC of everything after it
        std::uint16_t version,size;
        std::uint32_t number;                     // the highest one of a slot counts
        std::uint8_t slot,locked,current,spare;
        char name[md::title_length];              // padded with zeros
        std::uint16_t mutes,sector[patterns],spare2;
        std::uint32_t record[patterns];           // the check of each pattern record
    };
    static_assert(sizeof(Root)==804);              // no padding: it goes to the chip as it is
    struct Memory { Root roots[slots+libraries],draft; SoundPool pool; std::uint32_t record[sectors]; std::uint8_t used[sectors],buffer[sector_bytes]; };
    ProjectStore(FlashPort& flash,Memory& memory):flash_(flash),m_(memory){}
    void scan();
    bool exists(unsigned slot) const {return m_.roots[slot].magic!=0;}
    const Root& root(unsigned slot) const {return m_.roots[slot];}
    int newest() const;                           // the slot saved or opened last, -1 = none
    unsigned free() const;
    bool read_only() const {return newer_;}       // written by newer firmware: left alone

    static std::uint32_t check(const std::uint8_t* record);
    // The record of a pattern in the memory's buffer; false when it does not fit.
    bool encode(const md::InstrumentSnapshot&,unsigned swing);
    std::uint32_t encoded_check() const {return check(m_.buffer);}
    bool read(const Root&,unsigned pattern,md::InstrumentSnapshot&,std::uint8_t& swing) const;

    SoundPool& pool() const {return m_.pool;}
    // A whole library: equal entries of plain bytes. Pages that did not change are not written again.
    bool write_library(Library,const void* entries,unsigned count,unsigned bytes);
    unsigned read_library(Library,void* entries,unsigned most,unsigned bytes) const;

    // Writing: fill in draft(), put() what changed, then commit() or abandon().
    Root& draft(){return m_.draft;}
    void start(const Root* from);
    bool put(unsigned pattern);                   // the record in the buffer
    bool commit();
    void abandon();
    bool remove(unsigned slot);
private:
    FlashPort& flash_;
    Memory& m_;
    std::uint32_t number_=0;
    unsigned next_=0;
    bool newer_=false,writing_=false;
    bool root_at(unsigned sector,Root&) const;
    void count_used();
    int write(const std::uint8_t* data,unsigned size);   // to a free sector, checked; its number or -1
    void stop();
};
