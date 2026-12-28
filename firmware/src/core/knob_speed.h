#pragma once
#include <algorithm>
#include <cmath>
namespace md {
// How far a value moves for the clicks of one encoder. Turned slowly every click is one step; faster, a click counts for more, so
// that a quick twist crosses the range. Pressed while turning, a click is at least four steps, as reported for Elektron's boxes.
// Written from how those are described to feel: their own code is not public. The four numbers are there to be tuned by hand.
struct KnobSpeed {
    static constexpr float slow=10,gain=.14f,most=8;   // clicks a second up to which nothing changes; extra steps for each one above; the limit
    static constexpr float pressed=4;
    double at=-1;float speed=0,rest=0;int way=0;
    int steps(int clicks,bool push,double now){
        if(!clicks)return 0;
        const int direction=clicks>0?1:-1;const double gap=now-at;
        if(direction!=way||gap>.15||gap<0){speed=rest=0;}                    // a new movement starts slowly
        else speed+=.5f*(float(std::abs(clicks)/std::max(gap,.004))-speed);
        way=direction;at=now;
        const float each=std::max(push?pressed:1.f,std::clamp(1+(speed-slow)*gain,1.f,most));
        rest+=each*float(std::abs(clicks));
        const int whole=int(rest);rest-=float(whole);return direction*whole;
    }
};
}
