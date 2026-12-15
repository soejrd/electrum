// The Seed voice bench (seed/voice-bench) on the desktop: every MD voice fits a bench
// slot, plays all its hits and stays in range, and the bench's split rendering
// gives exactly the samples of the voice rendered straight through.
#include "../seed/voice-bench/voice_bench.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

int main() {
    auto bench = std::make_unique<VoiceBench>();
    int bad = 0;
    constexpr unsigned seconds = 6, blocks = unsigned(VoiceBench::rate) * seconds / VoiceBench::block;
    std::vector<float> one(blocks * VoiceBench::block), direct(one.size());
    std::vector<unsigned char> state(VoiceBench::slot_bytes + 16);
    for(unsigned v = 0; v < bench_voice_count; ++v) {
        const md_voice* voice = bench_voices[v];
        if(!VoiceBench::fits(v)) { std::printf("%s needs %zu bytes, slot %zu\n", voice->name, voice->state_bytes, VoiceBench::slot_bytes); bad = 1; continue; }
        // Sixteen instances: a hit on every sixteenth, all finite and under full scale.
        bench->request(v, 16);
        const unsigned start = bench->counting().hits;
        float block[VoiceBench::block], peak = 0;
        double energy = 0;
        for(unsigned b = 0; b < blocks; ++b) {
            bench->render_block(block);
            for(float x : block) { if(!std::isfinite(x)) bad = 1; peak = std::fmax(peak, std::fabs(x)); energy += double(x) * x; }
        }
        const unsigned hits = bench->counting().hits - start;
        // One instance against the voice rendered straight through, hit for hit.
        bench->request(v, 1);
        const unsigned before = bench->counting().hits;
        for(unsigned b = 0; b < blocks; ++b) bench->render_block(&one[b * VoiceBench::block]);
        void* s = state.data() + (16 - reinterpret_cast<std::uintptr_t>(state.data()) % 16) % 16;
        voice->init(s);
        // The bench's knobs: machines.json defaults (the bench looks them up by name).
        std::string key(voice->name);
        for(char& c : key) if(c == '-') c = '_';
        for(int m = 0; m < md::machine_count; ++m)
            if(key == md::machine_names[m]) for(unsigned c = 0; c < voice->control_count; ++c) voice->set_control(s, c, md::machine_defaults[m][c]);
        std::uint64_t frame = 0;
        unsigned step = 0;
        while(frame < direct.size()) {
            const std::uint64_t hit = std::uint64_t(double(step) * VoiceBench::step_frames + 0.5);
            if(frame == hit) { if(step % 16 == 0) voice->trigger(s); ++step; continue; }
            const unsigned n = unsigned(std::min<std::uint64_t>(hit, direct.size()) - frame);
            voice->render(s, &direct[frame], n);
            frame += n;
        }
        unsigned differ = 0;
        for(std::size_t i = 0; i < one.size(); ++i) differ += one[i] != direct[i] * 0.5f;
        const bool ok = hits >= seconds * 8 - 1 && peak > 1e-4f && peak < 1.0f && !differ && bench->counting().hits - before >= seconds / 2;
        std::printf("%-8s %5zu bytes  16 voices: %u hits, peak %.2f, rms %.3f  one voice: %s\n", voice->name, voice->state_bytes, hits, peak,
                    std::sqrt(energy / (blocks * VoiceBench::block)), differ ? "DIFFERS" : "identical to straight rendering");
        if(!ok) { std::printf("%s fails\n", voice->name); bad = 1; }
    }
    return bad;
}
