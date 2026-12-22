#include "core/tr808.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace md;
namespace {
Controls defaults(int lane) { Controls c{}; for (unsigned i = 0; i < source_controls; ++i) c[i] = tr808_lanes[lane].defaults[i]; return c; }
int slot(int lane, Tr808Role role) { for (int i = 0; i < 8; ++i) if (tr808_lanes[lane].controls[i] == role) return i; return -1; }
Hit hit(int note = 60, int vel = 127) { Hit h; h.trigger.note = std::uint8_t(note); h.trigger.velocity = std::uint8_t(vel); return h; }
std::vector<float> render(Tr808& m, unsigned frames) { std::vector<float> o(frames); m.render(o.data(), frames); return o; }
double peak(const std::vector<float>& x, unsigned a = 0, unsigned b = ~0u) { double p = 0; for (unsigned i = a; i < std::min<unsigned>(b, x.size()); ++i) p = std::max(p, double(std::fabs(x[i]))); return p; }
double hz(const std::vector<float>& x, unsigned a, unsigned b) {
    int n = 0; unsigned first = 0, last = 0;
    for (unsigned i = a + 1; i < b; ++i) if (x[i - 1] <= 0 && x[i] > 0) { if (!n) first = i; last = i; ++n; }
    return n > 1 ? (n - 1) * double(sample_rate) / (last - first) : 0;
}
}

int main() {
    for (int lane = 0; lane < TR8_LANES; ++lane) {
        const char* name = tr808_lanes[lane].name;
        { // sounds at its defaults, stays finite and bounded, then goes quiet by itself
            Tr808 m(lane); assert(!m.active());
            m.note_on(hit(), defaults(lane)); assert(m.active());
            auto x = render(m, sample_rate * 8);
            for (float s : x) assert(std::isfinite(s) && std::fabs(s) < 8.f);
            std::printf("%s peak %.3f\n", name, peak(x));
            assert(peak(x) > .05 && !m.active() && peak(x, sample_rate * 7) == 0);
        }
        { // corners of the control space and velocity: finite and bounded
            for (int mask = 0; mask < 256; mask += 7) for (int v : {1, 64, 127}) {
                Controls c; for (int i = 0; i < 8; ++i) c[i] = (mask >> i & 1) ? 127 : 0;
                Tr808 m(lane); m.note_on(hit(36 + mask % 48, v), c);
                for (float s : render(m, sample_rate)) assert(std::isfinite(s) && std::fabs(s) < 8.f);
            }
        }
        { // chunk-size invariance and independent instances; retrigger and reset
            Tr808 a(lane), b(lane), other(lane);
            a.note_on(hit(), defaults(lane)); b.note_on(hit(), defaults(lane));
            auto x = render(a, 30000); std::vector<float> y(30000);
            for (unsigned i = 0, n; i < 30000; i += n) { n = std::min(37u, 30000 - i); b.render(y.data() + i, n); float d[16]; other.render(d, 16); for (float v : d) assert(v == 0); }
            assert(x == y);
            a.note_on(hit(), defaults(lane)); assert(peak(render(a, 2000)) > 0);
            a.reset(); assert(!a.active()); assert(peak(render(a, 1000)) == 0);
            Tr808 fresh(lane), again(lane); fresh.note_on(hit(), defaults(lane)); again.note_on(hit(), defaults(lane));
            assert(render(fresh, 5000) == render(again, 5000));   // deterministic per instance
        }
        { // velocity: a soft hit is quieter
            Tr808 a(lane), b(lane); a.note_on(hit(60, 127), defaults(lane)); b.note_on(hit(60, 20), defaults(lane));
            assert(peak(render(b, 20000)) < .6 * peak(render(a, 20000)));
        }
        { // LEV lock overrides the base for that hit only; gate release keeps the tail
            Tr808 a(lane), b(lane); Hit h = hit(); const int lev = slot(lane, TR8_LEV); h.lock_mask = std::uint8_t(1u << lev); h.locks[lev] = 0;
            a.note_on(h, defaults(lane)); assert(peak(render(a, 20000)) == 0);
            a.note_on(hit(), defaults(lane)); assert(peak(render(a, 20000)) > 0);
            b.note_on(hit(), defaults(lane)); b.note_off(); assert(b.active());
        }
    }
    { // note tracking on a tuned voice: +12 notes is an octave on the low tom
        Tr808 a(TR8_LT), b(TR8_LT); a.note_on(hit(60), defaults(TR8_LT)); b.note_on(hit(72), defaults(TR8_LT));
        auto xa = render(a, sample_rate / 2), xb = render(b, sample_rate / 2);
        const double fa = hz(xa, 4410, 13230), fb = hz(xb, 4410, 13230);
        std::printf("LT note 60 %.1f Hz, note 72 %.1f Hz\n", fa, fb);
        assert(std::fabs(fa / 92.6 - 1) < .05 && std::fabs(fb / fa - 2) < .06);
    }
    { // TUNE on the kick moves its settled pitch; DEC lengthens it
        Controls lo = defaults(TR8_BD), hi = lo; hi[slot(TR8_BD, TR8_TUNE)] = 127;
        Tr808 a(TR8_BD), b(TR8_BD); a.note_on(hit(), lo); b.note_on(hit(), hi);
        auto xa = render(a, sample_rate), xb = render(b, sample_rate);
        assert(hz(xb, 8820, 22050) > 1.7 * hz(xa, 8820, 22050));
        Controls longer = lo; longer[slot(TR8_BD, TR8_DEC)] = 127;
        Tr808 c(TR8_BD), d(TR8_BD); c.note_on(hit(), longer); d.note_on(hit(), lo);
        auto xc = render(c, sample_rate * 2), xd = render(d, sample_rate * 2);
        assert(peak(xc, sample_rate / 2, sample_rate) > 4 * peak(xd, sample_rate / 2, sample_rate));
    }
    std::puts("tr808 ok");
}
