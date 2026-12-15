// SPDX-License-Identifier: GPL-3.0-only
// The MONO2K/FM+ md_voice adapters (src/md_voice_mono2k.c) against the desktop machines
// (MonoSynth, FmStat): the same samples from a trigger until the release ends, then
// silence while asleep, and later hits as loud as the always-running machine's.
#include "core/mono_synth.h"
#include "core/fm_stat.h"
#include "core/catalog.h"
#include "md_voice_mono2k.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

static double rms(const float* x, unsigned n) { double e = 0; for(unsigned i = 0; i < n; ++i) e += double(x[i]) * x[i]; return std::sqrt(e / n); }

int main() {
    assert(md_voice_m2k_fits());
    const md_voice* voices[] = {
#define ENTRY(v) &md_voice_m2k_##v,
        MD_VOICE_MONO2K(ENTRY)
#undef ENTRY
    };
    int bad = 0;
    constexpr unsigned gate = 4410, span = 22050, chunk = 37; // a hit every half second
    for(const md_voice* voice : voices) {
        std::string key(voice->name);
        for(char& c : key) if(c == '-') c = '_';
        int m = 0;
        while(m < md::machine_count && key != md::machine_names[m]) ++m;
        assert(m < md::machine_count);
        std::unique_ptr<md::Machine> machine;
        if(m == 2) machine = std::make_unique<md::FmStat>(); else machine = std::make_unique<md::MonoSynth>(md::mono_models[m]);
        md::Controls knobs;
        for(int c = 0; c < 8; ++c) knobs[c] = md::machine_defaults[m][c];
        machine->set_base(knobs);
        alignas(16) static unsigned char state[8192];
        assert(voice->state_bytes <= sizeof state);
        voice->init(state);
        for(unsigned c = 0; c < 8; ++c) voice->set_control(state, c, knobs[c]);
        md_voice_m2k_note(state, 48, 100, gate);
        md::Hit hit; hit.trigger.note = 48; hit.trigger.velocity = 100;
        std::vector<float> a(span), b(span);
        double awake_s = 0, voice_s = 0, first_rms = 0;
        unsigned differ = 0, asleep = 0, loud = 0;
        float worst = 0, lo_a = 1e9f, hi_a = -1e9f, lo_b = 1e9f, hi_b = -1e9f;
        for(int h = 0; h < 8; ++h) {
            auto t0 = std::chrono::steady_clock::now();
            machine->note_on(hit, knobs);
            machine->render(a.data(), gate);
            machine->note_off();
            machine->render(a.data() + gate, span - gate);
            auto t1 = std::chrono::steady_clock::now();
            voice->trigger(state);
            for(unsigned i = 0; i < span; i += chunk) {
                voice->render(state, b.data() + i, std::min(chunk, span - i));
                if(i > gate + 441 && !md_voice_m2k_awake(state)) asleep += std::min(chunk, span - i);
            }
            auto t2 = std::chrono::steady_clock::now();
            awake_s += std::chrono::duration<double>(t1 - t0).count();
            voice_s += std::chrono::duration<double>(t2 - t1).count();
            if(h == 0) for(unsigned i = 0; i < span; ++i) differ += a[i] != b[i];
            for(float x : b) loud += !std::isfinite(x) || std::fabs(x) > 1.0f;
            const double ra = rms(a.data(), gate), rb = rms(b.data(), gate);
            if(h == 0) first_rms = ra;
            if(ra > 1e-6) { const float da = float(20 * std::log10(ra)), db = float(20 * std::log10(rb)); lo_a = std::fmin(lo_a, da); hi_a = std::fmax(hi_a, da); lo_b = std::fmin(lo_b, db); hi_b = std::fmax(hi_b, db); }
        }
        // Noise and free-running oscillators make hits differ by themselves; ask that the
        // sleeping voice's hits stay inside the always-running machine's own range, give or take 1 dB.
        const bool inside = lo_b > lo_a - 1.0f && hi_b < hi_a + 1.0f;
        const bool ok = !differ && !loud && inside && first_rms > 1e-4 && asleep > 0;
        std::printf("%-8s %5zu bytes  first hit %s, hits %.1f..%.1f dB (always running %.1f..%.1f), asleep %4.1f%%, cost %3.0f%% of always running\n",
                    voice->name, voice->state_bytes, differ ? "DIFFERS" : "identical", lo_b, hi_b, lo_a, hi_a,
                    100.0 * asleep / (8.0 * span), 100.0 * voice_s / awake_s);
        if(!ok) { std::printf("%s fails (rms %.5f)\n", voice->name, first_rms); bad = 1; }
    }
    return bad;
}
