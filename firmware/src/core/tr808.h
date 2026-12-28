#pragma once
// TR-808 voices from 8W8 by A Thousand Details - https://github.com/athousanddetails/schwung-8W8
// (GPL-3.0 with additional terms, see vendor-src/8w8/NOTICE). One machine per
// 808 instrument; the circuits are 8W8's, converted to single precision.
#include "engine.h"
#include "tr808_lane_table.h"
#include <cstddef>

namespace md {
namespace tr808 { class Lane; }

class Tr808 final : public Machine {
public:
    explicit Tr808(int lane);
    ~Tr808() override;
    bool accepts(const Trigger&) const override { return true; }
    void set_base(const Controls& base) override { base_ = base; }
    void set_fine(const Controls& hundredths) override { fine_ = hundredths; }
    void note_on(const Hit& hit, const Controls& base) override;
    void note_off() override {}   // one-shots, as on the 808
    void reset() override;
    void render(float* mono, std::uint32_t frames) override;
    bool active() const;
    int lane() const { return lane_; }
private:
    int lane_;
    Controls base_{}, fine_{};
    static constexpr std::size_t lane_bytes = 640;   // sizeof(tr808::Lane) at most
    alignas(std::max_align_t) unsigned char memory_[lane_bytes];
    tr808::Lane* voice_;                   // in memory_
};
} // namespace md
