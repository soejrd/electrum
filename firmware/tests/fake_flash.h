#pragma once
// A pretend flash chip: programming only clears bits, erasing works on whole sectors, and the power can fail
// after any number of steps (one step: 32 bytes programmed or a quarter of a sector erased).
#include "../seed/instrument/store.h"
#undef NDEBUG
#include <cassert>
#include <vector>
struct FakeFlash final : FlashPort {
    std::vector<std::uint8_t> bytes=std::vector<std::uint8_t>(ProjectStore::sectors*ProjectStore::sector_bytes,0xFF);
    long steps=0,power=-1;                 // power: steps left, -1 = stays on
    unsigned erased=0;int broken=-1;       // broken: a sector that keeps a bit stuck
    bool open=false;
    bool step(){++steps;if(power<0)return true;if(!power)return false;--power;return true;}
    const std::uint8_t* at(std::uint32_t offset) override {assert(offset<bytes.size());return bytes.data()+offset;}
    void begin() override {assert(!open);open=true;}
    void end() override {assert(open);open=false;}
    bool erase(std::uint32_t offset) override {
        assert(open&&offset%4096==0&&offset<bytes.size());++erased;
        for(unsigned i=0;i<4096;++i){if(i%1024==0&&!step())return false;bytes[offset+i]=0xFF;}
        return true;
    }
    bool program(std::uint32_t offset,const std::uint8_t* data,std::uint32_t size) override {
        assert(open&&offset%4096+size<=4096&&offset+size<=bytes.size());
        for(std::uint32_t i=0;i<size;++i){if(i%32==0&&!step())return false;bytes[offset+i]&=data[i];}
        if(int(offset/4096)==broken)bytes[offset+size/2]^=1;
        return true;
    }
};
