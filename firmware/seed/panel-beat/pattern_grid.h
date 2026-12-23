#pragma once
// The owner's pattern as the audio callback reads it: one velocity per track and
// step (0 = rest). The main loop edits the live side at any time, or fills the other
// side and queues it; the audio callback then takes it over at the first step.
#include <atomic>
#include <cstdint>

template<unsigned step_count> struct StepGrid {
    static constexpr unsigned tracks=16,steps=step_count;
    struct Side { std::atomic<std::uint8_t> velocity[tracks][steps]{}; std::atomic<std::uint8_t> swing{0}; std::atomic<std::uint16_t> muted{0}; };   // muted: pattern mutes, so they change with the pattern
    Side sides[2];
    std::atomic<std::uint8_t> live{0};
    std::atomic<bool> queued{false};
    std::atomic<bool> restart{false};       // back to the first step while playing
    std::atomic<std::uint16_t> muted{0};    // global mutes: no new hits; what sounds rings out
    // Main loop. False: the queued side went live just before this call.
    bool withdraw(){ return queued.exchange(false,std::memory_order_acq_rel); }
    Side& now(){ return sides[live.load(std::memory_order_acquire)]; }
    Side& next(){ return sides[live.load(std::memory_order_acquire)^1u]; }
    void queue(){ queued.store(true,std::memory_order_release); }
    // Audio callback.
    bool turn(){                            // true: another pattern
        if(!queued.exchange(false,std::memory_order_acq_rel))return false;
        live.store(live.load(std::memory_order_relaxed)^1u,std::memory_order_release);return true;
    }
    int hit(unsigned track,unsigned step) const {
        const Side& side=sides[live.load(std::memory_order_relaxed)];
        if((muted.load(std::memory_order_relaxed)|side.muted.load(std::memory_order_relaxed))>>track&1)return 0;
        return side.velocity[track][step].load(std::memory_order_relaxed);
    }
};
using PatternGrid=StepGrid<16>;
