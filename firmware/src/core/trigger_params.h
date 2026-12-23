// SPDX-License-Identifier: MIT
#pragma once
// TRIGGER page: ROOT VEL LEN COND / RTRG RATE MICR GATE. Every value is stored as 0..127; enumerations map by eidx like the display.
#include <algorithm>
#include <array>
#include <cmath>
namespace md {
inline constexpr int trigger_count=8;
using TriggerValues=std::array<int,trigger_count>;
inline constexpr TriggerValues trigger_defaults{{60,127,18,0,0,32,64,0}};
inline int eidx(int v,int n){return std::min(n-1,v*n/128);}
inline int eraw(int index,int n){return (index*128+n-1)/n;}   // smallest raw value that maps to index
// LEN: a plain dial, gate length in steps = 0.5 * 2^(7*v/127): 1/32 note up to 4 bars; 18 is one step.
inline double len_steps(int v){return .5*std::exp2(7.0*std::clamp(v,0,127)/127.0);}
// RATE: 1/32 1/24 1/16 1/12 1/8 1/6 1/4 1/3, in sixths of a step.
inline constexpr int rate_sixths[8]={3,4,6,8,12,16,24,32};
inline int pulses_of(int v){return 1+v*8/128;}
// COND: 0 ALL, 1..4 P75 P50 P25 P12, 5..13 loops 1:2 2:2 1:3 2:3 3:3 1:4 2:4 3:4 4:4, 14 FILL, 15 NFILL, 16 1ST, 17 N1ST.
inline constexpr int cond_count=18;
inline constexpr int cond_percent[5]={100,75,50,25,12};
inline constexpr int cond_loop[9][2]={{1,2},{2,2},{1,3},{2,3},{3,3},{1,4},{2,4},{3,4},{4,4}};
// One click of the knob; enumerations go to the next option.
inline int turn_trigger(int control,int now,int direction){
    constexpr int options[trigger_count]={0,0,0,cond_count,8,8,0,4};
    if(const int n=options[control])return eraw(std::clamp(eidx(now,n)+direction,0,n-1),n);
    return std::clamp(now+direction,0,127);
}
inline int trigger_min(int){return 0;}
inline int trigger_max(int){return 127;}
// Schema 11 and older stored LEN as sixteenths of a step (1..127) and COND as a probability percentage.
inline int migrate_len(int old){
    double steps=std::max(old/16.0,.5);
    return std::clamp(int(std::lround(127.0/7.0*std::log2(steps/.5))),0,127);
}
inline int migrate_cond(int percent){int index=percent>=88?0:percent>=62?1:percent>=37?2:percent>=18?3:4;return eraw(index,cond_count);}
}
