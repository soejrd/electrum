#pragma once
// Plays one MD or MONO2K/FM+ voice on up to sixteen instances and times its rendering.
// No hardware access: the same class runs in the desktop test (tests/voice_bench_test.cpp).
//
// At 120 BPM, instance n hits on sixteenth n of every bar (so sixteen instances give
// a hit on every sixteenth), with the machine's default knobs (machines.json).
// A kit puts sixteen different voices on the instances instead, hit one per sixteenth,
// all together on each bar, or all together on every quarter note. Rendering is 44.1 kHz in 64-frame
// blocks, linearly resampled for a 48 kHz codec.
#include "voices.h"
#include "core/catalog.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

class VoiceBench {
public:
    static constexpr unsigned max_instances = 16, block = 64;
    // Largest voice: the PI metal voices (PI-RC, CC, HH), 12,908 bytes.
    static constexpr std::size_t slot_bytes = 13 * 1024;
    static constexpr double rate = 44100.0, step_frames = rate * 60.0 / 120.0 / 4.0;

    // Counters for the main loop. Cycles are of the voice renders only.
    struct Stats { std::uint64_t cycles = 0; std::uint32_t worst = 0, blocks = 0, hits = 0; };
    std::uint32_t (*clock)() = nullptr; // cycle counter, or null: no timing

    static bool fits(unsigned voice) { return bench_voices[voice]->state_bytes <= slot_bytes; }

    // Kits: sixteen voices (indices into bench_voices) and how they are hit.
    enum Pattern : unsigned { spread, unison, quarters, patterns };
    static constexpr unsigned kits = 2;
    static constexpr const char* kit_names[kits] = { "HEAVY", "TYPICAL" };
    static constexpr const char* pattern_names[patterns] = { "spread", "unison", "quarters" };
    static constexpr unsigned char kit_voices[kits][max_instances] = {
        // PI RS SD RC CC HH MT BD ML, EFM CY BD RS CB SD, TRX CY B2 OH: the costliest sixteen.
        { 26, 22, 27, 28, 29, 23, 21, 24, 20, 13, 17, 18, 14, 8, 12, 7 },
        // TRX BD SD CP CH OH CY RS CB, EFM BD SD HH XT, PI BD SD MA RC.
        { 0, 1, 3, 6, 7, 8, 4, 5, 13, 14, 19, 15, 21, 22, 25, 27 },
    };
    // kit 1..kits, 0 = back to one voice. Applied at the next block.
    void request_kit(unsigned kit, Pattern pattern) {
        wanted_.store(std::uint32_t(kit) << 16 | std::uint32_t(pattern) << 20 | std::uint32_t(max_instances) << 8,
                      std::memory_order_relaxed);
    }
    unsigned kit() const { return kit_; }
    Pattern pattern() const { return pattern_; }
    const md_voice* voice_at(unsigned i) const { return bench_voices[kit_ ? kit_voices[kit_ - 1][i] : voice_]; }

    // From another thread: applied at the next block. instances 0 = silence.
    void request(unsigned voice, unsigned instances) {
        wanted_.store(std::uint32_t(voice) | std::uint32_t(instances) << 8, std::memory_order_relaxed);
    }
    unsigned voice() const { return voice_; }
    const Stats& counting() const { return stats_[live_]; } // the copy being counted, for the test
    unsigned instances() const { return instances_; }
    // Main loop: take the counters since the last call (the audio side keeps the other copy).
    Stats take() {
        swap_.store(true, std::memory_order_release);
        while(swap_.load(std::memory_order_acquire)) {}
        Stats s = stats_[live_ ^ 1u];
        stats_[live_ ^ 1u] = Stats{};
        return s;
    }

    // One 64-frame block, mono, already mixed. Public for the desktop test.
    void render_block(float* mix) {
        apply();
        std::memset(mix, 0, sizeof(float) * block);
        Stats& s = stats_[live_];
        std::uint32_t spent = 0;
        unsigned done = 0;
        while(done < block) {
            // Split the block at the next hit so that it lands on its frame.
            unsigned n = block - done;
            if(next_hit_ - frame_ < n) n = unsigned(next_hit_ - frame_);
            if(n) {
                const std::uint32_t start = clock ? clock() : 0;
                for(unsigned i = 0; i < instances_; ++i) {
                    float out[block];
                    voice_at(i)->render(slot_[i].bytes, out, n);
                    for(unsigned f = 0; f < n; ++f) mix[done + f] += out[f];
                }
                if(clock) spent += clock() - start;
                done += n; frame_ += n;
            }
            if(frame_ == next_hit_) {
                const unsigned i = step_ % 16;
                for(unsigned k = 0; k < instances_; ++k) {
                    const bool hit = pattern_ == spread ? k == i : pattern_ == unison ? i == 0 : i % 4 == 0;
                    if(hit) { voice_at(k)->trigger(slot_[k].bytes); ++s.hits; }
                }
                ++step_;
                next_hit_ = hit_frame(step_);
            }
        }
        for(unsigned f = 0; f < block; ++f) mix[f] *= gain_;
        s.cycles += spent; ++s.blocks;
        if(spent > s.worst) s.worst = spent;
        if(swap_.load(std::memory_order_acquire)) { live_ ^= 1u; swap_.store(false, std::memory_order_release); }
    }

    // One 48 kHz output frame (both channels the same).
    float output_frame() {
        while(phase_ >= 1.0) {
            phase_ -= 1.0;
            previous_ = current_;
            if(pos_ == block) { render_block(out_); pos_ = 0; }
            current_ = out_[pos_++];
        }
        const float v = previous_ + float(phase_) * (current_ - previous_);
        phase_ += rate / 48000.0;
        return v;
    }

private:
    void apply() {
        const std::uint32_t w = wanted_.load(std::memory_order_relaxed);
        const unsigned voice = w & 255u, count = w >> 8 & 255u, kit = w >> 16 & 15u, pattern = w >> 20 & 3u;
        if(voice == voice_ && count == instances_ && kit == kit_ && pattern == pattern_) return;
        voice_ = voice < bench_voice_count && fits(voice) ? voice : 0;
        kit_ = kit <= kits ? kit : 0;
        pattern_ = kit_ && pattern < patterns ? Pattern(pattern) : spread;
        instances_ = count > max_instances ? max_instances : count;
        for(unsigned i = 0; i < instances_; ++i) {
            const md_voice* v = voice_at(i);
            const unsigned char* knobs = defaults(v->name);
            v->init(slot_[i].bytes);
            for(unsigned c = 0; c < v->control_count && knobs; ++c) v->set_control(slot_[i].bytes, c, knobs[c]);
        }
        gain_ = instances_ ? 0.5f / float(instances_) : 0.0f; // sixteen loud PI tails do add up
        step_ = 0; frame_ = 0; next_hit_ = 0;
    }
    static std::uint64_t hit_frame(unsigned step) { return std::uint64_t(double(step) * step_frames + 0.5); }
    // machines.json defaults by name; the voices spell TRX_BD as "TRX-BD".
    static const unsigned char* defaults(const char* name) {
        char key[16]{};
        for(unsigned i = 0; i + 1 < sizeof key && name[i]; ++i) key[i] = name[i] == '-' ? '_' : name[i];
        for(int m = 0; m < md::machine_count; ++m) if(!std::strcmp(md::machine_names[m], key)) return md::machine_defaults[m];
        return nullptr;
    }

    struct alignas(16) Slot { unsigned char bytes[slot_bytes]; };
    Slot slot_[max_instances];
    std::atomic<std::uint32_t> wanted_{0};
    std::atomic<bool> swap_{false};
    Stats stats_[2];
    unsigned live_ = 0, voice_ = 0, instances_ = 0, step_ = 0, pos_ = block, kit_ = 0;
    Pattern pattern_ = spread;
    std::uint64_t frame_ = 0, next_hit_ = 0;
    double phase_ = 1.0;
    float gain_ = 0.5f, previous_ = 0, current_ = 0, out_[block]{};
};
