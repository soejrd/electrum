#pragma once
// Plays one MD or MONO2K/FM+ voice on up to sixteen instances and times its rendering.
// No hardware access: the same class runs in the desktop test (tests/voice_bench_test.cpp).
//
// At 120 BPM, instance n hits on sixteenth n of every bar (so sixteen instances give
// a hit on every sixteenth), with the machine's default knobs (machines.json). Rendering is 44.1 kHz in 64-frame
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
                    bench_voices[voice_]->render(slot_[i].bytes, out, n);
                    for(unsigned f = 0; f < n; ++f) mix[done + f] += out[f];
                }
                if(clock) spent += clock() - start;
                done += n; frame_ += n;
            }
            if(frame_ == next_hit_) {
                const unsigned i = step_ % 16;
                if(i < instances_) { bench_voices[voice_]->trigger(slot_[i].bytes); ++s.hits; }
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
        const unsigned voice = w & 255u, count = w >> 8 & 255u;
        if(voice == voice_ && count == instances_) return;
        voice_ = voice < bench_voice_count && fits(voice) ? voice : 0;
        instances_ = count > max_instances ? max_instances : count;
        const md_voice* v = bench_voices[voice_];
        const unsigned char* knobs = defaults(v->name);
        for(unsigned i = 0; i < instances_; ++i) {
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
    unsigned live_ = 0, voice_ = 0, instances_ = 0, step_ = 0, pos_ = block;
    std::uint64_t frame_ = 0, next_hit_ = 0;
    double phase_ = 1.0;
    float gain_ = 0.5f, previous_ = 0, current_ = 0, out_[block]{};
};
