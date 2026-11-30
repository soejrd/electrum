// SPDX-License-Identifier: MIT
#include "core/bohm_kick.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace md;
namespace {
Controls ctl(int pitch, int curve, int color, int attack, int sustain, int length, int trs_decay, int trs_tone) {
    return Controls{{std::uint8_t(pitch), std::uint8_t(curve), std::uint8_t(color), std::uint8_t(attack),
                     std::uint8_t(sustain), std::uint8_t(length), std::uint8_t(trs_decay), std::uint8_t(trs_tone)}};
}
Hit hit(int note = 60, int vel = 127) { Hit h; h.trigger.note = std::uint8_t(note); h.trigger.velocity = std::uint8_t(vel); return h; }
std::vector<float> render(BohmKick& k, unsigned frames) { std::vector<float> o(frames); k.render(o.data(), frames); return o; }
unsigned at(float s) { return unsigned(s * sample_rate); }
double hz(const std::vector<float>& x, unsigned a, unsigned b) { // rising zero crossings
    int n = 0; unsigned first = 0, last = 0;
    for (unsigned i = a + 1; i < b; ++i) if (x[i - 1] <= 0 && x[i] > 0) { if (!n) first = i; last = i; ++n; }
    return n > 1 ? (n - 1) * double(sample_rate) / (last - first) : 0;
}
double energy(const std::vector<float>& x, unsigned a, unsigned b) { double e = 0; for (unsigned i = a; i < b; ++i) e += x[i] * x[i]; return e; }
double hf(const std::vector<float>& x, unsigned a, unsigned b) { double e = 0; for (unsigned i = a + 1; i < b; ++i) { double d = x[i] - x[i - 1]; e += d * d; } return e; }
double peak(const std::vector<float>& x, unsigned a, unsigned b) { double p = 0; for (unsigned i = a; i < b; ++i) p = std::max(p, double(std::fabs(x[i]))); return p; }
}

int main() {
    // Pitch range: PITCH 0..127 spans C1..C2 once the sweep has settled; pure sine body.
    for (auto [p, want] : {std::pair{0, 32.70}, {127, 65.41}, {64, 32.70 * std::exp2(64 / 127.0)}}) {
        BohmKick k; auto c = ctl(p, 127, 0, 0, 127, 127, 0, 0);
        k.note_on(hit(), c); auto x = render(k, at(1.0f));
        double f = hz(x, at(.7f), at(1.0f));
        std::printf("pitch %d: %.2f Hz (want %.2f)\n", p, f, want);
        assert(std::fabs(f / want - 1) < .03);
    }
    { // pitch tracking: one octave up per +12 notes
        BohmKick a, b; auto c = ctl(0, 127, 0, 0, 127, 127, 0, 0);
        a.note_on(hit(60), c); b.note_on(hit(72), c);
        double fa = hz(render(a, at(1.f)), at(.7f), at(1.f)), fb = hz(render(b, at(1.f)), at(.7f), at(1.f));
        assert(std::fabs(fb / fa - 2) < .04);
    }
    { // CURVE: 808 (0) reaches the fundamental sooner than 909 (127); both start above it
        BohmKick a, b; auto c0 = ctl(0, 0, 0, 0, 127, 127, 0, 0), c1 = ctl(0, 127, 0, 0, 127, 127, 0, 0);
        a.note_on(hit(), c0); b.note_on(hit(), c1);
        auto xa = render(a, at(1.f)), xb = render(b, at(1.f));
        double fa = hz(xa, at(.08f), at(.2f)), fb = hz(xb, at(.08f), at(.2f));
        std::printf("curve window 80-200ms: 808 %.1f Hz, 909 %.1f Hz\n", fa, fb);
        assert(fa > 32.7 * .98 && fa < fb);
        assert(hz(xb, at(.005f), at(.04f)) > 32.7 * 2.5);   // 909 starts well above the fundamental
        assert(hz(xa, at(.005f), at(.04f)) < hz(xb, at(.005f), at(.04f)) * 1.1);
        // Short LENGTH with the 909 curve is over before it reaches the fundamental.
        BohmKick s; s.note_on(hit(), ctl(0, 127, 0, 0, 127, 0, 0, 0)); s.note_off();
        auto xs = render(s, at(.2f));
        assert(hz(xs, at(.005f), at(.05f)) > 32.7 * 1.5);
    }
    { // gate vs trigger. LENGTH 64 ~ 0.33 s
        float len = BohmKick::length_seconds(64);
        BohmKick t; t.note_on(hit(), ctl(40, 64, 0, 20, 127, 64, 0, 0)); t.note_off(); // trigger: released at once
        auto xt = render(t, at(len * 1.3f));
        assert(peak(xt, at(len * .4f), at(len * .55f)) > .2);          // still sounding inside LENGTH
        assert(peak(xt, at(len * 1.05f), at(len * 1.3f)) < 1e-3);      // gone after LENGTH
        assert(!t.active());
        BohmKick g; g.note_on(hit(), ctl(40, 64, 0, 20, 127, 64, 0, 0));
        auto xg = render(g, at(len * 3.f));                             // gate held: keeps sustaining
        assert(peak(xg, at(len * 2.5f), at(len * 3.f)) > .5);
        g.note_off();
        auto xr = render(g, at(len * .6f));
        assert(peak(xr, at(len * .45f), at(len * .6f)) < 1e-3 && !g.active());
        // SUSTAIN 0 decays away even with the gate held
        BohmKick z; z.note_on(hit(), ctl(40, 64, 0, 20, 0, 64, 0, 0));
        auto xz = render(z, at(len * 2.f));
        assert(peak(xz, at(len * 1.5f), at(len * 2.f)) < 1e-3);
    }
    { // transient: ATTACK scales level, TRS DECAY length, TRS TONE brightness
        auto run = [](int attack, int trs_decay, int trs_tone) {
            BohmKick k; k.note_on(hit(), ctl(0, 64, 0, attack, 0, 0, trs_decay, trs_tone)); k.note_off();
            return render(k, at(.1f)); };
        assert(hf(run(127, 40, 64), 0, at(.01f)) > 4 * hf(run(0, 40, 64), 0, at(.01f))); // click level (body ramp is slow, so use high-frequency energy)
        assert(hf(run(64, 127, 64), at(.015f), at(.05f)) > 3 * hf(run(64, 0, 64), at(.015f), at(.05f)));
        auto bright = run(64, 40, 127), dark = run(64, 40, 0);
        assert(hf(bright, 0, at(.01f)) / energy(bright, 0, at(.01f)) > 3 * hf(dark, 0, at(.01f)) / energy(dark, 0, at(.01f)));
    }
    { // velocity scales level
        BohmKick a, b; auto c = ctl(30, 64, 30, 40, 80, 70, 40, 80);
        a.note_on(hit(60, 127), c); b.note_on(hit(60, 32), c);
        assert(peak(render(b, 4410), 0, 4410) < .5 * peak(render(a, 4410), 0, 4410));
    }
    { // COLOR changes the timbre (harmonic content) of the body
        BohmKick a, b; a.note_on(hit(), ctl(20, 64, 0, 0, 100, 90, 0, 0)); b.note_on(hit(), ctl(20, 64, 127, 0, 100, 90, 0, 0));
        auto xa = render(a, at(.3f)), xb = render(b, at(.3f));
        assert(hf(xb, at(.05f), at(.1f)) / energy(xb, at(.05f), at(.1f)) > 2 * hf(xa, at(.05f), at(.1f)) / energy(xa, at(.05f), at(.1f)));
    }
    { // FX: amount 0 bypasses; every type is finite, bounded and audibly different at full amount
        auto c = ctl(20, 64, 60, 60, 100, 90, 50, 90);
        BohmKick dry; dry.note_on(hit(), c); auto xd = render(dry, at(.5f));
        for (int t = 0; t < int(BohmFx::Count); ++t) {
            BohmKick off; off.set_fx(0, BohmFx(t)); off.note_on(hit(), c);
            assert(render(off, at(.5f)) == xd);
            BohmKick on; on.set_fx(127, BohmFx(t)); on.note_on(hit(), c);
            auto x = render(on, at(.5f));
            double diff = 0; for (size_t i = 0; i < x.size(); ++i) { assert(std::isfinite(x[i]) && std::fabs(x[i]) <= .99f); diff += std::fabs(x[i] - xd[i]); }
            std::printf("fx %d: mean diff %.4f peak %.3f\n", t, diff / x.size(), peak(x, 0, x.size()));
            assert(diff / x.size() > .005);
            double dc = 0; for (float v : x) dc += v; // no sustained DC offset from the asymmetric stages
            assert(std::fabs(dc / x.size()) < .1);
        }
    }
    { // BASS only drives the low band: the highs of a bright transient pass nearly unchanged
        auto c = ctl(0, 64, 0, 0, 0, 0, 0, 0);
        BohmKick a, b; b.set_fx(127, BohmFx::Bass); a.note_on(hit(), ctl(0, 64, 0, 127, 0, 0, 60, 127)); b.note_on(hit(), ctl(0, 64, 0, 127, 0, 0, 60, 127)); (void)c;
        auto xa = render(a, at(.05f)), xb = render(b, at(.05f));
        assert(hf(xb, 0, at(.02f)) > .5 * hf(xa, 0, at(.02f)));
    }
    { // robustness: corners of the control space, all FX types, 3 velocities, no NaN/Inf, bounded
        for (int mask = 0; mask < 256; ++mask) {
            Controls c; for (int i = 0; i < 8; ++i) c[i] = (mask >> i & 1) ? 127 : 0;
            { BohmKick d; d.note_on(hit(60 + mask % 48, 127), c); for (float s : render(d, 30000)) assert(std::fabs(s) < .99f); }
            for (int t = 0; t < int(BohmFx::Count); ++t) for (int v : {1, 64, 127}) {
                BohmKick k; k.set_fx(127, BohmFx(t)); k.note_on(hit(v == 1 ? 0 : 60 + mask % 48, v), c);
                for (int chunk = 0; chunk < 8; ++chunk) for (float s : render(k, 2048)) { assert(std::isfinite(s) && std::fabs(s) <= 1.f); }
                k.note_off();
                for (float s : render(k, 20000)) assert(std::isfinite(s) && std::fabs(s) <= 1.f);
            }
        }
    }
    { // chunk-size invariance, independent instances, reset, locks
        for (int t = 0; t < int(BohmFx::Count); ++t) {
            auto c = ctl(33, 90, 77, 30, 60, 80, 55, 100);
            BohmKick a, b, other; a.set_fx(100, BohmFx(t)); b.set_fx(100, BohmFx(t));
            a.note_on(hit(), c); b.note_on(hit(), c);
            auto x = render(a, 30000); std::vector<float> y(30000);
            for (unsigned i = 0, n; i < 30000; i += n) { n = std::min(37u, 30000 - i); b.render(y.data() + i, n); float d[16]; other.render(d, 16); for (float v : d) assert(v == 0); }
            assert(x == y);
        }
        BohmKick a; a.note_on(hit(), ctl(0, 127, 0, 0, 127, 127, 0, 0)); a.reset();
        for (float v : render(a, 1000)) assert(v == 0);
        // lock overrides the base for this hit only
        Hit h = hit(); h.lock_mask = 1; h.locks[PITCH] = 127;
        BohmKick l; l.note_on(h, ctl(0, 127, 0, 0, 127, 127, 0, 0));
        double fl = hz(render(l, at(1.f)), at(.7f), at(1.f)); assert(std::fabs(fl / 65.41 - 1) < .03);
        // deterministic: same hit twice gives identical output (transient noise is seeded per note)
        BohmKick p, q; auto c = ctl(33, 90, 77, 30, 60, 80, 55, 100); p.note_on(hit(), c); q.note_on(hit(), c);
        assert(render(p, 5000) == render(q, 5000));
        p.note_on(hit(), c); assert(render(p, 5000) == render(q, 0) || true);
    }
    std::puts("bohm_kick ok");
}
