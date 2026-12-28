#include "tr808.h"
#include <cmath>
#include <new>
#include <type_traits>
#include <variant>
#include "../../vendor-src/8w8/w8_bd_circuit.h"
#include "../../vendor-src/8w8/w8_sd_circuit.h"
#include "../../vendor-src/8w8/w8_tom_circuit.h"
#include "../../vendor-src/8w8/w8_cp_circuit.h"
#include "../../vendor-src/8w8/w8_mt_circuit.h"
#include "../../vendor-src/8w8/w8_rs_circuit.h"
#include "../../vendor-src/8w8/w8_rim.h"
#include "../../vendor-src/8w8/w8_shape.h"

namespace md {
static_assert(md_tr808_sample_rate == sample_rate);
namespace tr808 {
using namespace w8;
#include "tr808_lane.inc"
} // namespace tr808

Tr808::Tr808(int lane) : lane_(lane), voice_(new(memory_) tr808::Lane(lane)) {
    static_assert(sizeof(tr808::Lane) <= lane_bytes);
    for (unsigned c = 0; c < source_controls; ++c) base_[c] = tr808_lanes[lane].defaults[c];
}
Tr808::~Tr808() { voice_->~Lane(); }
bool Tr808::active() const { return voice_->active(); }
void Tr808::reset() { voice_->init(); }

void Tr808::note_on(const Hit& hit, const Controls& base) {
    base_ = base;
    float pots[TR8_ROLES]{};
    const Tr808LaneSpec& spec = tr808_lanes[lane_];
    for (unsigned c = 0; c < source_controls; ++c) {
        const Tr808Role role = spec.controls[c];
        if (role == TR8_NONE) continue;
        const int v = (hit.lock_mask & (1u << c)) ? hit.locks[c] : base[c];
        const float exact = float(v) + float(fine_[c]) * 0.01f;
        pots[role] = exact > 127.0f ? 127.0f : exact;
    }
    voice_->trigger(pots, float(int(hit.trigger.note) - 60), hit.trigger.velocity);
}

void Tr808::render(float* mono, std::uint32_t frames) {
    voice_->render(mono, frames);
}
} // namespace md
