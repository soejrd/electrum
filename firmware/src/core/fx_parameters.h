// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace md {
using FxValues=std::array<int,8>;
inline constexpr FxValues filter_defaults{{0,127,0,0,0,32,64,0}};
// Physical A-H order; DSP/storage arrays retain stable parameter indices.
inline constexpr std::array<int,8> filter_controls{{4,5,3,7,0,1,2,6}};
inline constexpr std::array<int,8> resonator_controls{{1,3,7,2,0,4,5,6}};
// Small discrete ranges get deliberate movement; continuous controls stay 1:1.
inline int encoder_divisor(int minimum,int maximum){return maximum>minimum&&maximum-minimum<8?8:1;}
struct EncoderDivider {
    int remainder=0;
    int step(int direction,int divisor){
        if((remainder<0&&direction>0)||(remainder>0&&direction<0))remainder=0;
        remainder+=direction;
        if(remainder>=divisor){remainder=0;return 1;}
        if(remainder<=-divisor){remainder=0;return -1;}
        return 0;
    }
};
inline constexpr FxValues resonator_defaults{{0,48,72,64,100,0,64,64}};
// Resonator slot 7 is EXCITE: 0 no new input, 64 unity, 127 ~4x input.
inline constexpr std::array<int,8> amp_controls{{0,1,3,2,4,5,6,7}};
inline constexpr FxValues amp_defaults{{0,100,0,64,0,0,64,127}};
// Schema 7: 0..8 are explicit tempo tags (1/2..1/512), 9..127 fixed Hz.
inline float amp_frequency(int value,int bpm){return value<9 ? bpm/120.f*float(1u<<value) : .25f*std::pow(12000.f,(value-9)/118.f);}
inline int amp_frequency_step(int old,int bpm,bool up,bool sync){
    float f=amp_frequency(old,bpm);
    if(sync){int best=up?8:0;for(int i=0;i<9;++i){float hz=amp_frequency(i,bpm);if(up&&hz>f*1.0001f){best=i;break;}if(!up&&hz<f*.9999f)best=i;}return best;}
    // Plain turns only visit fixed-Hz settings, never automatic tempo tags.
    float distance=1e9f;int best=old;
    for(int i=9;i<128;++i){float hz=amp_frequency(i,bpm);if(hz<bpm/120.f)continue;float d=up?hz-f:f-hz;if(d>f*.0001f&&d<distance){distance=d;best=i;}}
    return best;
}
inline int migrate_amp_frequency(int old){
    if(old<8)return old+1;
    float hz=.5f*std::pow(32000.f,(old-8)/119.f);
    return std::clamp(9+int(std::lround(118.f*std::log(hz/.25f)/std::log(12000.f))),9,127);
}
inline int fx_min(int page,int control){return page==1&&control==1?24:0;}
inline int fx_max(int page,int control){return page==2&&control==2?2:page==1?(control==0?4:control==1?96:127):127;}
}
