// SPDX-License-Identifier: MIT
// Length, speed, CHANGE, RESET and swing, counted against plain arithmetic.
#include "core/step_clock.h"
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
namespace {
struct Event { double at;int step,cycle; };
struct Run {
    md::StepClock clock;std::vector<Event> lane[md::StepClock::lanes];std::vector<double> changes;
    // Checks on the way that next() told the truth.
    void play(const md::Timing& t,double until,double length=1){
        clock.start(0);
        struct { double at=-1;int step=0,cycle=0; } said[md::StepClock::lanes];
        for(double at;(at=clock.due(length,t))<until;clock.advance(length)){
            if(clock.change_point(t))changes.push_back(at);
            const unsigned mask=clock.arrive(length,t);
            for(int l=0;l<md::StepClock::lanes;++l)if(mask>>l&1){
                lane[l].push_back({at,clock.step(l),clock.cycle(l)});
                if(said[l].at>=0)assert(std::fabs(said[l].at-at)<1e-9&&said[l].step==clock.step(l)&&said[l].cycle==clock.cycle(l));
                const auto n=clock.next(l,t);assert(n.ticks>0&&clock.after(l,n,t)>0);
                said[l].at=clock.time(n.ticks,length,t,n.wraps);said[l].step=n.step;said[l].cycle=n.cycle;
            }
        }
    }
};
bool near(double a,double b){return std::fabs(a-b)<1e-9;}
}
int main(){
    {   // As it always was: sixteen steps, all tracks alike.
        Run r;r.play(md::default_timing(),40);
        for(int l:{0,7,15,16}){assert(r.lane[l].size()==40);for(int i=0;i<40;++i){const auto& e=r.lane[l][std::size_t(i)];assert(near(e.at,i)&&e.step==i%16&&e.cycle==i/16);}}
        assert(r.changes.size()==2&&near(r.changes[0],16)&&near(r.changes[1],32));
    }
    const double take[]={8,4,2,4/3.,1,2/3.,.5};
    for(int speed=0;speed<md::speed_count;++speed)for(int length:{1,2,5,16,17,64}){   // PER PATTERN: one length and speed for all
        auto t=md::default_timing();t.length=length;t.speed=speed;t.reset=3;t.change=7;t.track_length[4]=9;   // the rest is for PER TRACK
        Run r;r.play(t,600);
        for(std::size_t i=0;i<r.lane[4].size();++i){const auto& e=r.lane[4][i];assert(near(e.at,double(i)*take[speed])&&e.step==int(i)%length&&e.cycle==int(i)/length);}
        assert(near(r.changes.at(0),length*take[speed]));
    }
    {   // PER TRACK: every track at its own pace, all from the start again at RESET.
        auto t=md::default_timing();t.per_track=1;t.reset=20;
        for(int i=0;i<16;++i){t.track_length[i]=3+i*4;t.track_speed[i]=i%7;}
        Run r;r.play(t,200);
        for(int l=0;l<16;++l){
            std::size_t n=0;int cycle=-1;
            for(int start=0;start<200;start+=20)for(int k=0;k*take[l%7]<20-1e-9;++k){
                const auto& e=r.lane[l].at(n++);cycle+=k%(3+l*4)==0;
                assert(near(e.at,start+k*take[l%7])&&e.step==k%(3+l*4)&&e.cycle==cycle);
            }
            assert(n==r.lane[l].size());
        }
        assert(r.changes.size()==9&&near(r.changes[0],20));
        for(std::size_t i=0;i<r.lane[16].size();++i)assert(r.lane[16][i].step==int(i)%20);
        // RESET INF: never again, and a queued pattern only gets in with CHANGE.
        t.reset=0;Run free;free.play(t,1000);assert(free.changes.empty()&&free.lane[0].size()==125&&free.lane[0][124].step==124%3);
        assert(free.lane[16][70].step==6);
        t.change=24;Run change;change.play(t,100);assert(change.changes.size()==4&&near(change.changes[0],24)&&near(change.changes[3],96));
        t.reset=16;Run both;both.play(t,100);assert(both.changes.size()==4&&near(both.changes[0],24)&&both.lane[16][16].step==0);
    }
    for(int swing:{50,57,66,80}){   // Swing: every second sixteenth is late, whatever the speed of the track.
        auto t=md::default_timing();t.per_track=1;t.swing=swing;for(int i=0;i<7;++i)t.track_speed[i]=i;
        Run r;r.play(t,64);const double late=swing/50.-1;
        for(std::size_t i=0;i<64;++i)assert(near(r.lane[4][i].at,double(i)+(i&1?late:0)));
        for(std::size_t i=0;i<32;++i)assert(near(r.lane[2][i].at,double(i)*2));      // eighths stay
        for(int l=0;l<7;++l)for(std::size_t i=1;i<r.lane[l].size();++i)assert(r.lane[l][i].at>r.lane[l][i-1].at+.19);
    }
    {   // An odd length: the swing starts again with the pattern.
        auto t=md::default_timing();t.length=5;t.swing=60;Run r;r.play(t,20);
        for(std::size_t i=0;i<20;++i)assert(near(r.lane[0][i].at,double(i)+(i%5&1?.2:0)));
    }
    {   // Settings change while it plays: no lane gets lost, and going back brings all tracks together.
        md::StepClock c;auto t=md::default_timing();c.start(0);unsigned seen=0;double before=-1;
        for(int n=0;n<200000;++n){
            if(n%97==0){md::set_timing(t,n/97%8,n%16,n*7919%1100);assert(md::valid_timing(t));}
            const double at=c.due(1,t);assert(at>before-1&&std::isfinite(at));before=at;
            const unsigned mask=c.arrive(1,t);seen|=mask;
            for(int l=0;l<17;++l)if(mask>>l&1){assert(c.step(l)>=0&&c.step(l)<md::StepClock::length_of(l,t));const auto next=c.next(l,t);assert(next.ticks>0&&next.step>=0&&next.step<64&&c.after(l,next,t)>0);}
            c.advance(1);
        }
        assert(seen==0x1FFFF);
        t=md::default_timing();for(int n=0;n<400;++n){c.due(1,t);c.arrive(1,t);c.advance(1);}
        for(int l=0;l<16;++l)assert(c.step(l)==c.step(16));
    }
    std::puts("step clock: ok");
}
