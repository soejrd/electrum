// SPDX-License-Identifier: MIT
// Offline host only: allocation, argument parsing and WAV I/O stay here.
#include "core/efm_bd.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void u16(FILE* f, unsigned v) { std::fputc(v & 255, f); std::fputc((v >> 8) & 255, f); }
static void u32(FILE* f, unsigned v) { u16(f, v & 65535); u16(f, v >> 16); }
int main(int argc, char** argv) {
    const char* path = "md-core.wav";
    unsigned chunk = 64;
    for(int i = 1; i < argc; ++i) {
        if(!std::strcmp(argv[i], "--output") && i + 1 < argc) path = argv[++i];
        else if(!std::strcmp(argv[i], "--chunk") && i + 1 < argc) {
            char* end = nullptr;
            const auto n = std::strtoul(argv[++i], &end, 10);
            if(!*argv[i] || *end || n < 1 || n > 65536) { std::fputs("chunk must be 1..65536\n", stderr); return 2; }
            chunk = static_cast<unsigned>(n);
        } else { std::fputs("usage: md_core_render [--output FILE.wav] [--chunk 1..65536]\n", stderr); return 2; }
    }
    std::vector<std::max_align_t> storage((md::EfmBd::required_bytes() + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
    md::EfmBd voice(storage.data(), storage.size() * sizeof(std::max_align_t));
    if(!voice.ready()) return 1;
    md::Engine engine(voice);
    // Two seconds: four hits; pitch lock on the second, restored on the third.
    md::Hit hit;
    for(unsigned i = 0; i < 4; ++i) {
        hit.lock_mask = i == 1 ? 1 : 0; hit.locks[0] = 88;
        if(!engine.enqueue_hit(i * 22050, hit)) return 1;
    }
    FILE* out = std::fopen(path, "wb");
    if(!out) { std::perror(path); return 1; }
    constexpr unsigned frames = md::sample_rate * 2, bytes = frames * 4;
    std::fwrite("RIFF", 1, 4, out); u32(out, 36 + bytes); std::fwrite("WAVEfmt ", 1, 8, out);
    u32(out, 16); u16(out, 1); u16(out, 2); u32(out, md::sample_rate);
    u32(out, md::sample_rate * 4); u16(out, 4); u16(out, 16);
    std::fwrite("data", 1, 4, out); u32(out, bytes);
    std::vector<float> buffer(chunk);
    double peak = 0;
    for(unsigned pos = 0; pos < frames;) {
        const auto n = std::min(chunk, frames - pos);
        if(!engine.render(buffer.data(), n)) { std::fclose(out); return 1; }
        for(unsigned i = 0; i < n; ++i) {
            if(!std::isfinite(buffer[i])) { std::fclose(out); return 1; }
            peak = std::max(peak, std::abs(double(buffer[i])));
            // Conservative offline monitoring level; not the instrument mixer.
            const auto sample = static_cast<int>(std::clamp(buffer[i] * 0.25f, -1.0f, 1.0f) * 32767);
            u16(out, static_cast<unsigned>(sample) & 65535); u16(out, static_cast<unsigned>(sample) & 65535);
        }
        pos += n;
    }
    const bool failed = std::ferror(out);
    const auto close_result = std::fclose(out);
    if(failed || close_result) return 1;
    std::printf("%s: 2 s stereo PCM16 at 44100 Hz, EFM-BD, peak before monitoring gain %.6f\n", path, peak);
}
