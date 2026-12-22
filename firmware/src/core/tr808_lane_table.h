// TR-808 lane tables from 8W8 (vendor-src/8w8, GPL-3.0 with additional terms;
// "8W8 by A Thousand Details - https://github.com/athousanddetails/schwung-8W8").
// Pot ranges and defaults are 8W8's w8_params.h; base notes, trims and the
// velocity gain are w8_engine.cpp's, at upstream 1dbef27.
#pragma once

namespace md {
constexpr unsigned md_tr808_sample_rate = 44100;

enum Tr808LaneId { TR8_BD, TR8_SD, TR8_LT, TR8_MT, TR8_HT, TR8_LC, TR8_MC, TR8_HC,
                   TR8_RS, TR8_CL, TR8_MA, TR8_CP, TR8_CB, TR8_CH, TR8_OH, TR8_CY, TR8_LANES };
// What a SOURCE control does on a lane; TR8_NONE marks unused encoders.
enum Tr808Role { TR8_TUNE, TR8_ATK, TR8_DEC, TR8_TONE, TR8_SNAP, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_ROLES, TR8_NONE = TR8_ROLES };

struct Tr808Pot { float min, max; bool exp; };
struct Tr808LaneSpec {
    const char* name;
    Tr808Pot tune, decay;
    float base_note;   // MIDI note at TUNE 64 (unused by the ratio-tuned metal lanes)
    float trim;        // 8W8 kit balance, applied before the drive stage
    Tr808Role controls[8];
    unsigned char defaults[8];
};

constexpr Tr808Pot tr808_drive{0.0f, 10.0f, false}, tr808_level{0.0f, 2.0f, false};
constexpr float tr808_full_velocity_gain = 1.9921260f;   // W8_FULL_VELOCITY_GAIN
constexpr float tr808_volume = 100.0f / 127.0f;           // 8W8 master volume at its default

#define TR8_N TR8_NONE
constexpr Tr808LaneSpec tr808_lanes[TR8_LANES] = {
    {"808_BD", {-12, 12, false}, {0.10f, 8.0f, true}, 34.00f, 0.2964f, {TR8_TUNE, TR8_ATK, TR8_DEC, TR8_TONE, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N}, {64, 24, 87, 42, 0, 0, 64, 64}},
    {"808_SD", {-12, 12, false}, {0.10f, 8.0f, true}, 65.00f, 0.1953f, {TR8_TUNE, TR8_DEC, TR8_SNAP, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N}, {64, 108, 89, 0, 0, 64, 64, 64}},
    {"808_LT", {-2, 2, false}, {0.06f, 2.0f, true}, 42.02f, 0.4110f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 68, 0, 0, 64, 64, 64, 64}},
    {"808_MT", {-2, 2, false}, {0.06f, 2.0f, true}, 48.58f, 0.4199f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 56, 0, 0, 64, 64, 64, 64}},
    {"808_HT", {-2, 2, false}, {0.06f, 2.0f, true}, 54.83f, 0.3917f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 53, 0, 0, 64, 64, 64, 64}},
    {"808_LC", {-2, 2, false}, {0.06f, 2.0f, true}, 55.88f, 0.3750f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 58, 0, 0, 64, 64, 64, 64}},
    {"808_MC", {-2, 2, false}, {0.06f, 2.0f, true}, 62.49f, 0.3899f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 36, 0, 0, 64, 64, 64, 64}},
    {"808_HC", {-2, 2, false}, {0.06f, 2.0f, true}, 67.55f, 0.3843f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 34, 0, 0, 64, 64, 64, 64}},
    {"808_RS", {-12, 12, false}, {0.005f, 0.2f, true}, 91.62f, 0.2643f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 40, 0, 0, 64, 64, 64, 64}},
    {"808_CL", {-12, 12, false}, {0.0f, 1.0f, false}, 99.20f, 2.6005f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 64, 0, 0, 64, 64, 64, 64}},
    {"808_MA", {-12, 12, false}, {0.01f, 0.3f, true}, 113.0f, 0.6142f, {TR8_TUNE, TR8_ATK, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N}, {64, 32, 51, 0, 0, 64, 64, 64}},
    {"808_CP", {-12, 12, false}, {0.35f, 2.8f, true}, 71.00f, 3.9640f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 64, 0, 0, 64, 64, 64, 64}},
    {"808_CB", {0.5f, 2.0f, true}, {0.10f, 2.0f, true}, 0.0f, 0.1219f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 62, 0, 0, 64, 64, 64, 64}},
    {"808_CH", {0.5f, 2.0f, true}, {0.03f, 0.5f, true}, 0.0f, 0.0021f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 47, 0, 0, 64, 64, 64, 64}},
    {"808_OH", {0.5f, 2.0f, true}, {0.08f, 1.5f, true}, 0.0f, 0.0402f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 74, 0, 0, 64, 64, 64, 64}},
    {"808_CY", {0.5f, 2.0f, true}, {0.40f, 6.0f, true}, 0.0f, 5.9505f, {TR8_TUNE, TR8_DEC, TR8_DRIV, TR8_DIST, TR8_LEV, TR8_N, TR8_N, TR8_N}, {64, 70, 0, 0, 64, 64, 64, 64}},
};
#undef TR8_N
} // namespace md
