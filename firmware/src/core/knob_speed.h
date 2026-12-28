#pragma once
#include <algorithm>
#include <cmath>
namespace md {
// How far a value moves for the clicks of one encoder, in hundredths of a step. At about ten clicks a second a click is one step;
// faster it counts for more, so that a quick twist crosses the range, and slower, where the value has decimals, for less. Pressed
// while turning, a click is at least four steps, as reported for Elektron's boxes. Written from how those are described to feel:
// their own code is not public. The numbers are there to be tuned by hand. Level: SETTINGS > SYSTEM > KNOB SPEED, 0 (OFF) always
// one step, 5 as the numbers stand, 9 almost twice as steep.
struct KnobSpeed {
    static constexpr int levels=10,normal=5;
    static constexpr float even=10,gain=.14f,most=8;   // clicks a second for one step; extra steps for each one above; the limit at level 5
    static constexpr float creep=2,least=.01f;         // clicks a second up to which a click is the smallest part of a step
    static constexpr float pressed=4;
    double at=-1;float speed=0,rest=0;int way=0;
    void turned(int clicks,double now){
        const int direction=clicks>0?1:-1;const double gap=now-at;
        if(direction!=way||gap>.5||gap<0){speed=rest=0;}                     // a new movement starts slowly
        else if(gap>.15)speed=float(std::abs(clicks)/gap);
        else speed+=.5f*(float(std::abs(clicks)/std::max(gap,.004))-speed);
        way=direction;at=now;
    }
    // After turned(): signed hundredths; whole steps only, unless the value has decimals.
    int travel(int clicks,bool push,int level,bool decimals){
        float each=1;
        if(level>0){
            const float by=float(level)/normal;
            each=std::clamp(1+(speed-even)*gain*by,1.f,1+(most-1)*by);
            if(decimals&&speed<even)each=std::pow(least,1-std::clamp((speed-creep)/(even-creep),0.f,1.f));   // ten times finer for every four clicks a second less
        }
        if(push)each=std::max(each,pressed);
        rest+=100*each*float(std::abs(clicks));
        const int part=decimals?1:100,whole=int(rest+.001f)/part*part;
        rest-=float(whole);return way*whole;
    }
};
}
