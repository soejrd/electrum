// SPDX-License-Identifier: MIT
#pragma once
#include <array>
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
inline int fx_min(int page,int control){return page==1&&control==1?24:0;}
inline int fx_max(int page,int control){return page==1?(control==0?4:control==1?96:127):127;}
}
