// SPDX-License-Identifier: MIT
#pragma once
#include "engine.h"
#include "md_voice_instance.h"

namespace md {
// Memory is supplied/initialized before Engine is constructed. No ownership or
// allocation in the adapter. Noncopyable because instance state is unique.
class EfmBd final : public Machine {
public:
    static std::size_t required_bytes(const char* suffix = "EFM_BD");
    EfmBd(void* memory, std::size_t bytes, const char* suffix = "EFM_BD");
    EfmBd(const EfmBd&) = delete;
    EfmBd& operator=(const EfmBd&) = delete;
    bool ready() const { return ready_; }
    bool accepts(const Trigger& trigger) const override;
    void set_base(const Controls& base) override;
    void set_fine(const Controls& hundredths) override;
    void note_on(const Hit& hit, const Controls& base) override;
    void note_off() override {} // one-shot decay; gate does not truncate it
    void reset() override;
    void render(float* mono, std::uint32_t frames) override;
private:
    void* memory_;
    bool ready_ = false;
    float gain_ = 1;
    double rate_ = 1, phase_ = 0;
    float history_[2]{};
    bool primed_ = false;
    Controls fine_{};
    bool refined_ = false; // a fraction was used since this voice was made
};
} // namespace md
