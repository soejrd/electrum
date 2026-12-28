// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "engine.h"
#include <cstddef>
namespace md {
class MonoSynth final:public Machine {
    static constexpr std::size_t context_bytes=2560;   // m2k_synth_size() at most; reset() checks
    alignas(std::max_align_t) unsigned char memory_[context_bytes];
    int model_,note_=60;Controls effective_{};int16_t block_[16]{};unsigned pos_=16;
    bool gate_=false;float level_=0,velocity_=1;
public:
    explicit MonoSynth(int model);
    bool accepts(const Trigger&)const override{return true;}
    void set_base(const Controls& v)override;
    void set_fine(const Controls& hundredths)override;
    void note_on(const Hit& h,const Controls& base)override;
    void note_off()override{gate_=false;}
    void reset()override;
    void external_note(int note)override;
    void render(float* out,uint32_t frames)override;
};
}
