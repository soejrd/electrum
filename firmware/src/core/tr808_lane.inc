// One TR-808 lane of 8W8 (vendor-src/8w8): its circuit, trigger mapping and
// drive stage, as w8_engine.cpp wires them, without the kit-wide parts (send
// FX, master drive/comp, the hat choke, the shared metal bank across tracks).
// The mapping, base notes and trims are 8W8's (GPL-3.0, see vendor-src/8w8).
//
// Included inside a namespace with the 8W8 voice classes visible, so that
// tests can instantiate the same lane code against the original
// double-precision 8W8 headers (see tests/tr808_upstream_test.cpp).
// Expects tr808_lane_table.h (lane ids and pot tables) to be included first.

// Pot position -> engineering value, as 8W8's pot_value().
inline float lane_pot(const Tr808Pot& p, float pot) {
    const float t = pot / 127.0f;
    if (p.exp && p.min > 0.0f) return p.min * powf(p.max / p.min, t);
    return p.min + (p.max - p.min) * t;
}

struct BankCowbell { SchmittBank bank; CowbellCircuit voice; };
struct BankHat { SchmittBank bank; HatCircuit voice; };
struct BankCymbal { SchmittBank bank; CymbalCircuit voice; };

class Lane {
public:
    explicit Lane(int id) : id_(id) { init(); }
    Lane(const Lane&) = delete;
    Lane& operator=(const Lane&) = delete;
    int id() const { return id_; }

    // Clears every circuit and filter state; the next hit starts from rest.
    void init() {
        const float sr = float(md_tr808_sample_rate);
        switch (id_) {
        case TR8_BD: v_.template emplace<CircuitBassDrum>().init(sr); break;
        case TR8_SD: v_.template emplace<CircuitSnare>().init(sr); break;
        case TR8_LT: case TR8_MT: case TR8_HT: v_.template emplace<TomCircuit>().init(sr, 0); break;
        case TR8_LC: case TR8_MC: case TR8_HC: v_.template emplace<TomCircuit>().init(sr, 1); break;
        case TR8_RS: v_.template emplace<RimLane>().init(sr); break;
        case TR8_CL: v_.template emplace<ClaveCircuit>().init(sr); break;
        case TR8_MA: v_.template emplace<MaracasCircuit>().init(sr); break;
        case TR8_CP: v_.template emplace<ClapCircuit>().init(sr); break;
        case TR8_CB: { auto& m = v_.template emplace<BankCowbell>(); m.bank.init(sr); m.voice.init(sr, &m.bank); break; }
        case TR8_CH: case TR8_OH: { auto& m = v_.template emplace<BankHat>(); m.bank.init(sr); m.voice.init(sr, &m.bank, id_ == TR8_OH); break; }
        default: { auto& m = v_.template emplace<BankCymbal>(); m.bank.init(sr); m.voice.init(sr, &m.bank); break; }
        }
        crush_[0] = crush_[1] = 0.0f;
        hit_gain_ = 1.0f; drive_ = 0.0f; dist_ = 0; level_ = 1.0f;
    }

    // pots: 0..127 positions by Tr808Role, whole or with a fraction. note_offset: semitones from the
    // reference note (metal voices take it as a ratio). velocity 1..127.
    template <class Pot> void trigger(const Pot (&pots)[TR8_ROLES], float note_offset, int velocity) {
        const Tr808LaneSpec& s = tr808_lanes[id_];
        const float tune = lane_pot(s.tune, float(pots[TR8_TUNE]));
        const float decay = lane_pot(s.decay, float(pots[TR8_DEC]));
        const float decay01 = float(pots[TR8_DEC]) / 127.0f;
        drive_ = lane_pot(tr808_drive, float(pots[TR8_DRIV]));
        level_ = lane_pot(tr808_level, float(pots[TR8_LEV]));
        dist_ = int(pots[TR8_DIST] * 7 / 128);
        // 8W8 velocity line with Velocity (vel_depth) at its default, full depth.
        const int vi = velocity < 1 ? 1 : velocity > 127 ? 127 : velocity;
        const float vgain = tr808_full_velocity_gain * (float(vi) * (1.0f / 127.0f));
        float volts = 4.0f + 10.0f * ((vgain > 1.0f ? vgain : 1.0f) - 1.0f) / 3.0f;
        volts = volts < 4.0f ? 4.0f : volts > 14.0f ? 14.0f : volts;
        const float soft = vgain < 1.0f ? vgain : 1.0f;
        hit_gain_ = vgain;
        const float semis = tune + note_offset;          // note-tuned lanes
        const float ratio = powf(2.0f, semis / 12.0f);   // tune as a ratio around the panel pitch
        const float hz = midicps(s.base_note + semis);
        const float metal = tune * powf(2.0f, note_offset / 12.0f);
        switch (id_) {
        case TR8_BD:
            std::get<CircuitBassDrum>(v_).trigger(hz, decay01, float(pots[TR8_TONE]) / 127.0f,
                                                  float(pots[TR8_ATK]) / 127.0f, volts);
            hit_gain_ = soft; break;
        case TR8_SD:
            std::get<CircuitSnare>(v_).trigger(ratio, decay01, 0.5f, float(pots[TR8_SNAP]) / 127.0f, volts);
            hit_gain_ = soft; break;
        case TR8_LT: case TR8_MT: case TR8_HT: case TR8_LC: case TR8_MC: case TR8_HC:
            std::get<TomCircuit>(v_).trigger(hz, decay, volts);
            hit_gain_ = soft; break;
        case TR8_RS: { // note tracking can push 8W8's band edges past Nyquist; keep them below it
            const float top = 0.45f * float(md_tr808_sample_rate);
            const float lo = midicps(63.0f + semis), hi = midicps(118.0f + semis);
            std::get<RimLane>(v_).trigger(0, hz, decay * 9.12f, lo < top ? lo : top, hi < top ? hi : top);
            break;
        }
        case TR8_CL:
            std::get<ClaveCircuit>(v_).trigger(ratio, decay01, volts);
            hit_gain_ = soft; break;
        case TR8_MA:
            std::get<MaracasCircuit>(v_).trigger(ratio, decay, float(pots[TR8_ATK]) / 127.0f, volts);
            hit_gain_ = soft; break;
        case TR8_CP:
            std::get<ClapCircuit>(v_).trigger(ratio, decay, 0.010f, 0.0f);
            break;
        case TR8_CB: {
            auto& m = std::get<BankCowbell>(v_);
            m.bank.setRatio(metal); m.voice.setRatio(metal); m.voice.trigger(decay, volts);
            hit_gain_ = soft; break;
        }
        case TR8_CH: case TR8_OH: {
            auto& m = std::get<BankHat>(v_);
            m.bank.setRatio(metal); m.voice.trigger(decay, 4.0f); break;
        }
        default: {
            auto& m = std::get<BankCymbal>(v_);
            m.bank.setRatio(metal); m.voice.setRatio(metal); m.voice.trigger(decay, 4.0f); break;
        }
        }
    }

    bool active() const {
        return std::visit([](const auto& v) {
            if constexpr (has_bank<std::decay_t<decltype(v)>>) return v.voice.active();
            else return v.active();
        }, v_);
    }

    // Renders a block; once the voice has gone quiet the rest is silence (a
    // voice only starts in trigger()). 8W8 free-runs its metal bank between
    // hits. Here each track has its own bank and it only ticks while its voice
    // sounds, so an idle metal track costs nothing; hits still differ because
    // the bank's drift/jitter random walk carries on from the previous note.
    void render(float* out, unsigned frames) {
        unsigned i = 0;
        std::visit([&](auto& v) {
            using T = std::decay_t<decltype(v)>;
            for (; i < frames; ++i) {
                float raw;
                if constexpr (std::is_same_v<T, BankCowbell>) { if (!v.voice.active()) break; v.bank.tick(); raw = float(v.voice.process()); }
                else if constexpr (has_bank<T>) { if (!v.voice.active()) break; raw = float(v.voice.process(v.bank.tick())); }
                else { if (!v.active()) break; raw = float(v.process()); }
                out[i] = shape(raw);
            }
        }, v_);
        for (; i < frames; ++i) out[i] = 0.0f;
    }

private:
    template <class T> static constexpr bool has_bank =
        std::is_same_v<T, BankCowbell> || std::is_same_v<T, BankHat> || std::is_same_v<T, BankCymbal>;
    int id_;
    std::variant<CircuitBassDrum, CircuitSnare, TomCircuit, RimLane, ClaveCircuit, MaracasCircuit,
                 ClapCircuit, BankCowbell, BankHat, BankCymbal> v_;
    float crush_[W8_CRUSH_STATE];
    float hit_gain_ = 1.0f, drive_ = 0.0f, level_ = 1.0f;
    int dist_ = 0;
    float shape(float raw) {
        return w8_shape_st(raw * tr808_lanes[id_].trim, drive_, dist_, crush_) * level_ * hit_gain_ * tr808_volume;
    }
};
