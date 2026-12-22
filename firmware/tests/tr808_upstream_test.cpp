// Float port vs original 8W8 (double precision) for every TR-808 lane.
#include "core/tr808.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace tr808ref {
std::vector<float> render(int lane, const int (&pots)[md::TR8_ROLES], float note_offset, int velocity, unsigned frames);
}
using namespace md;

int main() {
    const unsigned frames = sample_rate * 2;
    double worst = 1e9;
    for (int lane = 0; lane < TR8_LANES; ++lane) {
        const Tr808LaneSpec& spec = tr808_lanes[lane];
        for (int setting = 0; setting < 4; ++setting) for (int velocity : {127, 70, 20}) {
            Controls c{};
            for (unsigned i = 0; i < source_controls; ++i) {
                const int def = spec.defaults[i];
                const int v = setting == 0 ? def : setting == 1 ? 0 : setting == 2 ? 127 : (def * 37 + 11 * int(i)) % 128;
                // keep DIST/DRIV at the default for settings 1/2 so the drive stage is
                // covered by setting 3 without crushing every comparison into noise
                c[i] = std::uint8_t((spec.controls[i] == TR8_DIST || spec.controls[i] == TR8_DRIV || spec.controls[i] == TR8_LEV) && setting < 3 ? def : v);
            }
            int pots[TR8_ROLES]{};
            for (unsigned i = 0; i < source_controls; ++i) if (spec.controls[i] != TR8_NONE) pots[spec.controls[i]] = c[i];
            const int note = setting == 3 ? 55 : 60;
            Tr808 port(lane); Hit h; h.trigger.note = std::uint8_t(note); h.trigger.velocity = std::uint8_t(velocity);
            port.note_on(h, c);
            std::vector<float> x(frames); port.render(x.data(), frames);
            const auto ref = tr808ref::render(lane, pots, float(note - 60), velocity, frames);
            double e = 0, d = 0, peak = 0;
            for (unsigned i = 0; i < frames; ++i) { e += double(ref[i]) * ref[i]; d += double(x[i] - ref[i]) * (x[i] - ref[i]); peak = std::fmax(peak, std::fabs(ref[i])); assert(std::isfinite(x[i])); }
            const double snr = d > 0 ? 10 * std::log10(e / d) : 300;
            // 10 ms RMS envelope difference while the reference is within 60 dB of its peak
            double env = 0; const unsigned w = sample_rate / 100;
            for (unsigned a = 0; a + w <= frames; a += w) {
                double er = 0, ex = 0; for (unsigned i = a; i < a + w; ++i) { er += double(ref[i]) * ref[i]; ex += double(x[i]) * x[i]; }
                if (er / w > peak * peak * 1e-6) env = std::fmax(env, std::fabs(10 * std::log10((ex + 1e-30) / er)));
            }
            double e50 = 0, d50 = 0; for (unsigned i = 0; i < sample_rate / 20; ++i) { e50 += double(ref[i]) * ref[i]; d50 += double(x[i] - ref[i]) * (x[i] - ref[i]); }
            std::printf("%s setting %d vel %3d: peak %.3f, SNR %.1f dB (first 50 ms %.1f dB), envelope within %.2f dB\n", spec.name, setting, velocity, peak, snr, d50 > 0 ? 10 * std::log10(e50 / d50) : 300.0, env);
            (void)snr;
            // Free-running oscillators drift in phase over long tails, so the
            // waveform check is on the strike; the tail is checked as an envelope.
            const double snr50 = d50 > 0 ? 10 * std::log10(e50 / d50) : 300.0;
            assert(snr50 > 45 && env < 1.5);
            worst = std::fmin(worst, snr50);
        }
    }
    std::printf("tr808_upstream ok, worst first-50 ms SNR %.1f dB\n", worst);
}
