// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "engine.h"
namespace md {
class FmStat final : public Machine {
public:
    bool accepts(const Trigger&) const override { return true; }
    void set_base(const Controls& values) override;
    void set_fine(const Controls& hundredths) override;
    void note_on(const Hit& hit,const Controls& base) override;
    void note_off() override { gate_=false; }
    void reset() override;
    void render(float* mono,std::uint32_t frames) override;
private:
    struct State { std::uint32_t ph[3]{},menv[1]{};std::int32_t ms[6]{};Controls eff{},part{}; } state_;   // part: 256ths on top of eff
    Controls base_{};
    std::int16_t block_[16]{};
    unsigned pos_=16;
    int note_=60;
    float level_=0,velocity_=1;
    bool gate_=false;
    void block();
};
}
