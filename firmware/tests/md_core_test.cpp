// SPDX-License-Identifier: MIT
#include "core/efm_bd.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CHECK(x) do { if(!(x)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while(0)
using Memory = std::vector<std::max_align_t>;
static Memory memory() { return Memory((md::EfmBd::required_bytes() + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t)); }
static constexpr std::uint32_t frames = 16384;

static std::vector<float> actual(unsigned chunk) {
    auto storage = memory();
    md::EfmBd voice(storage.data(), storage.size() * sizeof(std::max_align_t));
    CHECK(voice.ready());
    md::Engine engine(voice);
    md::Controls base; base.fill(64);
    base[1] = 100;
    CHECK(engine.enqueue_base(0, base));
    md::Hit hit;
    CHECK(engine.enqueue_hit(17, hit));
    hit.lock_mask = 1;
    hit.locks[0] = 90;
    CHECK(engine.enqueue_hit(2003, hit));
    hit.locks[0] = 40;
    CHECK(engine.enqueue_hit(4000, hit));
    hit.lock_mask = 0;
    CHECK(engine.enqueue_hit(8001, hit));
    std::vector<float> out(frames);
    for(unsigned pos = 0; pos < frames;) {
        const auto n = std::min(chunk, frames - pos);
        CHECK(engine.render(out.data() + pos, n)); pos += n;
    }
    CHECK(engine.position() == frames && engine.pending() == 0);
    return out;
}
static void reference_parity() {
    const auto rendered = actual(37);
    auto storage = memory();
    const auto* entry = md_voice_entry_for_suffix("EFM_BD");
    CHECK(md_voice_instance_init(storage.data(), entry) == 0);
    md::Controls base; base.fill(64); base[1] = 100;
    for(unsigned i = 0; i < 8; ++i) md_voice_instance_set_control(storage.data(), i, base[i]);
    md::Controls locks{};
    std::vector<float> reference(frames);
    // Independent direct-C driver: one sample at a time, no Engine scheduler.
    for(unsigned pos = 0; pos < frames; ++pos) {
        unsigned mask = 0;
        if(pos == 2003 || pos == 4000) { mask = 1; locks[0] = pos == 2003 ? 90 : 40; }
        if(pos == 17 || pos == 2003 || pos == 4000 || pos == 8001) {
            CHECK(md_voice_instance_latch_controls(storage.data(), mask, locks.data(), base.data()) == 0);
            md_voice_instance_trigger(storage.data());
        }
        md_voice_instance_render(storage.data(), reference.data() + pos, 1);
    }
    CHECK(std::memcmp(rendered.data(), reference.data(), frames * sizeof(float)) == 0);
    bool audible = false;
    for(auto v : rendered) { CHECK(std::isfinite(v)); audible |= v != 0; }
    CHECK(audible);
    for(unsigned chunk : {1u, 32u, 64u, 127u, 512u, frames}) {
        const auto out = actual(chunk);
        CHECK(std::memcmp(out.data(), reference.data(), frames * sizeof(float)) == 0);
    }
}
struct Fake final : md::Machine {
    struct Notice { std::uint64_t frame; bool on; md::Trigger trigger; };
    std::vector<Notice> notices;
    std::uint64_t clock = 0;
    md::Controls base{};
    bool active = false;
    bool accepts(const md::Trigger&) const override { return true; }
    void set_base(const md::Controls& b) override { base = b; }
    void note_on(const md::Hit& h, const md::Controls& b) override {
        CHECK(base == b); active = true; notices.push_back({clock, true, h.trigger});
    }
    void note_off() override { if(active) notices.push_back({clock, false, {}}); active = false; }
    void reset() override { clock = 0; active = false; }
    void render(float* out, std::uint32_t n) override { std::fill_n(out, n, active ? 1.0f : 0.0f); clock += n; }
};
static void event_contract() {
    Fake voice; md::Engine engine(voice);
    md::Hit hit; hit.trigger = {72, 93, 100, 10};
    CHECK(engine.enqueue_hit(3, hit));
    hit.trigger.note = 48; hit.trigger.gate_samples = 20;
    CHECK(engine.enqueue_hit(7, hit)); // supersedes old gate ending at 13
    hit.trigger.probability = 0;
    CHECK(engine.enqueue_hit(12, hit)); // must not release the previous voice
    float out[40]; CHECK(engine.render(out, 40));
    CHECK(voice.notices.size() == 4);
    CHECK(voice.notices[0].frame == 3 && voice.notices[0].on);
    CHECK(voice.notices[0].trigger.note == 72 && voice.notices[0].trigger.velocity == 93);
    CHECK(voice.notices[0].trigger.gate_samples == 10);
    CHECK(voice.notices[1].frame == 7 && !voice.notices[1].on);
    CHECK(voice.notices[2].frame == 7 && voice.notices[2].on);
    CHECK(voice.notices[3].frame == 27 && !voice.notices[3].on);
    for(unsigned i = 0; i < 40; ++i) CHECK(out[i] == (i >= 3 && i < 27 ? 1.0f : 0.0f));
    CHECK(!engine.enqueue_hit(39, hit)); // late command, no silent retiming
    CHECK(!engine.render(nullptr, 1));
    CHECK(engine.render(nullptr, 0));
    engine.reset(); CHECK(engine.position() == 0 && engine.pending() == 0);
    hit.trigger.probability = 101; CHECK(!engine.enqueue_hit(0, hit));
    hit.trigger.probability = 100; hit.trigger.gate_samples = 0; CHECK(!engine.enqueue_hit(0, hit));
    hit.trigger.gate_samples = 1;
    CHECK(engine.enqueue_hit(100, hit)); CHECK(!engine.enqueue_hit(99, hit));
    for(unsigned i = 1; i < md::Engine::capacity; ++i) CHECK(engine.enqueue_hit(100, hit));
    CHECK(!engine.enqueue_hit(100, hit));
    engine.reset(); CHECK(engine.pending() == 0);
    CHECK(!engine.enqueue_hit(UINT64_MAX, hit));
    // Fill, drain, wrap and refill the bounded ring without losing ordering.
    for(unsigned i = 0; i < md::Engine::capacity; ++i) CHECK(engine.enqueue_hit(i, hit));
    float drain[128]; CHECK(engine.render(drain, 128));
    CHECK(engine.pending() == 0);
    md::Controls base; base.fill(99);
    CHECK(engine.enqueue_base(128, base)); CHECK(engine.enqueue_hit(128, hit));
    CHECK(engine.render(drain, 1)); CHECK(voice.base == base);
    CHECK(engine.pending() == 0);
}
static std::vector<Fake::Notice> probability(unsigned chunk) {
    Fake voice; md::Engine engine(voice, 12345);
    md::Hit hit; hit.trigger.probability = 40; hit.trigger.gate_samples = 2;
    for(unsigned i = 0; i < 100; ++i) CHECK(engine.enqueue_hit(i * 5, hit));
    float buf[512];
    for(unsigned pos = 0; pos < 501;) {
        const auto n = std::min(chunk, 501 - pos); CHECK(engine.render(buf, n)); pos += n;
    }
    return voice.notices;
}
static void boundaries_and_adapters() {
    Fake voice; md::Engine engine(voice);
    md::Hit hit; hit.trigger.gate_samples = 5;
    CHECK(engine.enqueue_hit(0, hit)); CHECK(engine.enqueue_hit(5, hit));
    float out[11]; CHECK(engine.render(out, 5));
    CHECK(voice.notices.size() == 1); // frame 5 belongs to next callback
    CHECK(engine.render(out + 5, 6));
    CHECK(voice.notices.size() == 4);
    CHECK(!voice.notices[1].on && voice.notices[1].frame == 5);
    CHECK(voice.notices[2].on && voice.notices[2].frame == 5);
    auto a = memory(), b = memory();
    md::EfmBd va(a.data(), a.size() * sizeof(std::max_align_t));
    md::EfmBd vb(b.data(), b.size() * sizeof(std::max_align_t));
    md::EfmBd bad(nullptr, 0); CHECK(!bad.ready());
    md::Engine ea(va), eb(vb);
    hit.trigger.note = 72; CHECK(va.accepts(hit.trigger)); // trigger-note transposition supported
    hit.trigger.note = 60; hit.trigger.velocity = 0; CHECK(ea.enqueue_hit(0, hit));
    hit.trigger.velocity = 127; CHECK(eb.enqueue_hit(0, hit));
    std::vector<float> quiet(4096), loud(4096);
    CHECK(ea.render(quiet.data(), 4096)); CHECK(eb.render(loud.data(), 4096));
    CHECK(std::all_of(quiet.begin(), quiet.end(), [](float v) { return v == 0; }));
    CHECK(std::any_of(loud.begin(), loud.end(), [](float v) { return v != 0; }));
    eb.reset(); CHECK(eb.enqueue_hit(0, hit));
    std::vector<float> replay(4096); CHECK(eb.render(replay.data(), 4096)); CHECK(loud == replay);
}
int main() {
    reference_parity(); event_contract(); boundaries_and_adapters();
    const auto a = probability(1), b = probability(37);
    CHECK(!a.empty() && a.size() < 200 && a.size() == b.size());
    for(unsigned i = 0; i < a.size(); ++i) CHECK(a[i].frame == b[i].frame && a[i].on == b[i].on);
    std::puts("PASS: direct-C parity, seven callback sizes, trigger/gate/probability timing, queue rejection, reset and instance isolation");
}
