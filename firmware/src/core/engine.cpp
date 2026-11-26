// SPDX-License-Identifier: MIT
#include "engine.h"
#include <algorithm>
#include <limits>

namespace md {
Engine::Engine(Machine& machine, std::uint32_t seed) : machine_(machine) { reset(seed); }
void Engine::reset(std::uint32_t seed) {
    last_note_=60;hits_=0;
    machine_.note_off();
    machine_.reset();
    base_.fill(64);
    sounding_=applied_=base_;modulation_={};
    machine_.set_base(base_);
    head_ = count_ = 0;
    position_ = release_at_ = 0;
    random_ = seed ? seed : 1;
    gate_ = false;
}
bool Engine::enqueue(const Event& event) {
    if(count_ == capacity || event.frame < position_) return false;
    if(count_ && event.frame < events_[(head_ + count_ - 1) % capacity].frame) return false;
    events_[(head_ + count_) % capacity] = event;
    ++count_;
    return true;
}
bool Engine::enqueue_hit(std::uint64_t frame, const Hit& hit) {
    const auto& t = hit.trigger;
    if(t.note > 127 || t.velocity > 127 || t.probability > 100 || !t.gate_samples
       || frame > std::numeric_limits<std::uint64_t>::max() - t.gate_samples
       || !machine_.accepts(t)) return false;
    for(auto v : hit.locks) if(v > 127) return false;
    Event event;
    event.frame = frame;
    event.hit = hit;
    return enqueue(event);
}
bool Engine::enqueue_base(std::uint64_t frame, const Controls& base) {
    for(auto v : base) if(v > 127) return false;
    Event event;
    event.frame = frame;
    event.kind = Kind::base;
    event.base = base;
    return enqueue(event);
}
bool Engine::passes(std::uint8_t probability) {
    if(probability == 0) return false;
    if(probability == 100) return true;
    random_ ^= random_ << 13;
    random_ ^= random_ >> 17;
    random_ ^= random_ << 5;
    // Scale to [0,100) without modulo; deterministic for a given event/seed.
    return ((std::uint64_t(random_) * 100) >> 32) < probability;
}
void Engine::apply(const Event& event) {
    if(event.kind == Kind::base) {
        base_ = event.base;
        sounding_=applied_=base_;
        machine_.set_base(base_);
    } else if(passes(event.hit.trigger.probability)) {
        // Replace an active gate. Its old expiry can no longer release this hit.
        if(gate_) machine_.note_off();
        machine_.note_on(event.hit, base_);
        sounding_=base_;for(int c=0;c<8;++c)if(event.hit.lock_mask&(1<<c))sounding_[c]=event.hit.locks[c];applied_=sounding_;
        last_note_=event.hit.trigger.note;++hits_;
        release_at_ = position_ + event.hit.trigger.gate_samples;
        gate_ = true;
    }
}
bool Engine::render(float* mono, std::uint32_t frames) {
    if((frames && !mono) || position_ > std::numeric_limits<std::uint64_t>::max() - frames) return false;
    const auto end = position_ + frames;
    while(position_ < end) {
        // An expiring gate is released before a new hit at the same frame.
        if(gate_ && release_at_ == position_) {
            machine_.note_off();
            gate_ = false;
        }
        // Same-frame commands are applied in enqueue order (base before hit
        // when the caller wants the updated base on that hit).
        while(count_ && events_[head_].frame == position_) {
            apply(events_[head_]);
            head_ = (head_ + 1) % capacity;
            --count_;
        }
        auto until = end;
        if(count_) until = std::min(until, events_[head_].frame);
        if(gate_) until = std::min(until, release_at_);
        const auto n = static_cast<std::uint32_t>(until - position_);
        Controls adjusted=sounding_;for(int c=0;c<8;++c)adjusted[c]=static_cast<uint8_t>(std::clamp(int(adjusted[c])+modulation_[c],0,127));
        if(adjusted!=applied_){machine_.set_base(adjusted);applied_=adjusted;}
        machine_.render(mono, n);
        mono += n;
        position_ = until;
    }
    return true;
}
} // namespace md
