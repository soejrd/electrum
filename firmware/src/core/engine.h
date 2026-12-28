// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace md {
constexpr std::uint32_t sample_rate = 44100;
constexpr std::size_t source_controls = 8;
using Controls = std::array<std::uint8_t, source_controls>;

// Trigger-page data; source tuning remains a separate machine parameter.
// gate_samples is a resolved duration, not the eventual pattern/UI encoding.
struct Trigger {
    std::uint8_t note = 60;
    std::uint8_t velocity = 127;
    std::uint8_t probability = 100; // percentage; decided once at the event
    std::uint32_t gate_samples = 4410;
};
struct Hit {
    Trigger trigger{};
    std::uint8_t lock_mask = 0;
    Controls locks{};
};

// Host-independent, one instance per track. All calls are on the audio owner.
// Implementations must not allocate/block in these callbacks.
class Machine {
public:
    virtual ~Machine() = default;
    virtual bool accepts(const Trigger&) const = 0;
    virtual void set_base(const Controls&) = 0;
    // Hundredths on top of the controls that sound, from the next set_base() or note_on() on; machines that cannot use them ignore them.
    virtual void set_fine(const Controls&) {}
    virtual void note_on(const Hit&, const Controls& base) = 0;
    virtual void note_off() = 0;
    virtual void reset() = 0;
    virtual void external_note(int) {}
    virtual void render(float* mono, std::uint32_t frames) = 0;
};

// First M01 slice: one machine, explicit sample-timed events, mono output.
// No threads/OS/UI/SC dependencies. Queue and render share one owner; this is
// NOT the future network-thread-to-audio-thread command queue.
class Engine {
public:
    static constexpr std::size_t capacity = 128;
    explicit Engine(Machine& machine, std::uint32_t seed = 1);
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    bool enqueue_hit(std::uint64_t frame, const Hit& hit);
    bool enqueue_base(std::uint64_t frame, const Controls& base);
    void cancel(){count_=0;} // forget queued events; what sounds keeps sounding
    void modulation(const std::array<int,8>& offsets){modulation_=offsets;}
    bool render(float* mono, std::uint32_t frames);
    void reset(std::uint32_t seed = 1); // cancel events, release/reset voice, seek 0
    std::uint64_t position() const { return position_; }
    unsigned gate_remaining() const{return gate_&&release_at_>position_?unsigned(release_at_-position_):0;}
    unsigned hits() const{return hits_;}
    int last_note() const {return last_note_;}
    std::size_t pending() const { return count_; }
private:
    enum class Kind { base, hit };
    struct Event {
        std::uint64_t frame = 0;
        Kind kind = Kind::hit;
        Hit hit{};
        Controls base{};
    };
    bool enqueue(const Event& event);
    bool passes(std::uint8_t probability);
    void apply(const Event& event);
    Machine& machine_;
    std::array<Event, capacity> events_{};
    Controls base_{};
    Controls sounding_{},applied_{};
    std::array<int,8> modulation_{};
    std::size_t head_ = 0, count_ = 0;
    std::uint64_t position_ = 0, release_at_ = 0;
    std::uint32_t random_ = 1;
    unsigned hits_=0;
    int last_note_=60;
    bool gate_ = false;
};
} // namespace md
