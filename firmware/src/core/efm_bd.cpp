// SPDX-License-Identifier: MIT
#include "efm_bd.h"
#include <algorithm>
#include <cstdint>
#include <cmath>

namespace md {
std::size_t EfmBd::required_bytes(const char* suffix) {
    return md_voice_instance_footprint(md_voice_entry_for_suffix(suffix));
}
EfmBd::EfmBd(void* memory, std::size_t bytes, const char* suffix) : memory_(memory) {
    // The C wrapper aligns its inner DSP state, but its own header also needs
    // pointer alignment. Reject unsuitable caller buffers rather than invoke UB.
    ready_ = memory && reinterpret_cast<std::uintptr_t>(memory) % alignof(void*) == 0
        && bytes >= required_bytes(suffix)
        && md_voice_instance_init(memory, md_voice_entry_for_suffix(suffix)) == 0;
}
bool EfmBd::accepts(const Trigger& trigger) const {
    // ROOT is a per-hit playback-rate ratio around neutral MIDI note 60.
    // SOURCE PTCH stays independent; drum envelope time follows this ratio.
    return ready_ && trigger.note <= 127;
}
void EfmBd::set_base(const Controls& base) {
    if(ready_) for(unsigned i = 0; i < source_controls; ++i)
        md_voice_instance_set_control(memory_, i, base[i]);
}
void EfmBd::set_fine(const Controls& hundredths) {
    fine_ = hundredths;
    for(auto v : fine_) refined_ = refined_ || v;
}
void EfmBd::note_on(const Hit& hit, const Controls& base) {
    if(!ready_) return;
    md_voice_instance_latch_controls(memory_, hit.lock_mask, hit.locks.data(), base.data());
    if(refined_) md_voice_instance_refine(memory_, fine_.data(), hit.lock_mask);
    gain_ = hit.trigger.velocity / 127.0f; // harness law; not Digitone velocity calibration
    md_voice_instance_trigger(memory_);
    rate_ = hit.trigger.note == 60 ? 1.0 : std::exp2((int(hit.trigger.note)-60)/12.0);
    phase_=0;primed_=false;
}
void EfmBd::reset() {
    if(ready_) md_voice_instance_reset(memory_);
    gain_ = 1;rate_=1;phase_=0;primed_=false;
}
void EfmBd::render(float* mono, std::uint32_t frames) {
    if(!ready_) { std::fill_n(mono, frames, 0.0f); return; }
    if(refined_) md_voice_instance_refine(memory_, fine_.data(), 0);
    if(rate_!=1) {
        if(!primed_){md_voice_instance_render(memory_,history_,2);primed_=true;}
        for(std::uint32_t i=0;i<frames;++i){mono[i]=float(history_[0]+(history_[1]-history_[0])*phase_)*gain_;phase_+=rate_;while(phase_>=1){history_[0]=history_[1];md_voice_instance_render(memory_,history_+1,1);phase_-=1;}}
        return;
    }
    md_voice_instance_render(memory_, mono, frames);
    for(std::uint32_t i = 0; i < frames; ++i) mono[i] *= gain_;
}
} // namespace md
