// SPDX-License-Identifier: MIT
#pragma once
// Where every track is in the pattern: length and speed per pattern or per track, RESET, CHANGE and swing, after the
// PAGE SETUP and TEMPO menus of the Digitone II (manual OS 1.12, 7.5.1 and 10.11). Counts 24 ticks per quarter note.
// No allocation, no hardware access; the desktop engine and the Seed player use the same class.
#include <algorithm>
#include <array>
#include <cstdint>
namespace md {
constexpr int max_steps=64,page_steps=16,max_pages=max_steps/page_steps;
constexpr int speed_count=7,speed_normal=4,ticks_per_step=6,longest_cycle=1024;
inline constexpr int speed_ticks[speed_count]={48,24,12,8,6,4,3};   // 1/8X 1/4X 1/2X 3/4X 1X 3/2X 2X
constexpr int swing_least=50,swing_most=80;
constexpr int beat_swing(int late){return swing_least+(late+1)/2;}   // from how late every second sixteenth is, in percent of a step

struct Timing {
    int per_track;              // 0 PER PATTERN: all tracks have `length` and `speed`; 1 PER TRACK: their own
    int length,speed;
    int change,reset;           // PER TRACK only, in steps at 1X: change 0 = OFF, reset 0 = INF
    int swing;                  // 50..80: where in a pair of sixteenths the second one falls, in percent
    int track_length[16],track_speed[16];
    int length_of(int t)const{return per_track?track_length[t]:length;}
    int speed_of(int t)const{return per_track?track_speed[t]:speed;}
    int pages_of(int t)const{return (length_of(t)+page_steps-1)/page_steps;}
    int longest()const{int n=length;if(per_track)n=*std::max_element(track_length,track_length+16);return n;}
};
constexpr Timing default_timing(){
    Timing t{0,16,speed_normal,0,16,swing_least,{},{}};
    for(int i=0;i<16;++i){t.track_length[i]=16;t.track_speed[i]=speed_normal;}
    return t;
}
enum class TimingField { Swing, PerTrack, Length, Speed, Change, Reset, TrackLength, TrackSpeed, count };
constexpr int timing_min(TimingField f){return f==TimingField::Swing?swing_least:f==TimingField::Length||f==TimingField::TrackLength?1:0;}
constexpr int timing_max(TimingField f){
    switch(f){
        case TimingField::Swing:return swing_most;
        case TimingField::PerTrack:return 1;
        case TimingField::Length:case TimingField::TrackLength:return max_steps;
        case TimingField::Speed:case TimingField::TrackSpeed:return speed_count-1;
        default:return longest_cycle;
    }
}
inline int& timing_value(Timing& t,TimingField f,int track){
    switch(f){
        case TimingField::Swing:return t.swing;
        case TimingField::PerTrack:return t.per_track;
        case TimingField::Length:return t.length;
        case TimingField::Speed:return t.speed;
        case TimingField::Change:return t.change;
        case TimingField::Reset:return t.reset;
        case TimingField::TrackLength:return t.track_length[track];
        default:return t.track_speed[track];
    }
}
inline void set_timing(Timing& t,int field,int track,int value){const auto f=TimingField(field);timing_value(t,f,track)=std::clamp(value,timing_min(f),timing_max(f));}
inline bool valid_timing(const Timing& timing){
    Timing t=timing;
    for(int f=0;f<int(TimingField::count);++f)for(int i=0;i<(f<int(TimingField::TrackLength)?1:16);++i)
        if(const int v=timing_value(t,TimingField(f),i);v<timing_min(TimingField(f))||v>timing_max(TimingField(f)))return false;
    return true;
}

// Use, for every tick that is due: change_point() and perhaps start() with another pattern, arrive(), then advance().
class StepClock {
public:
    static constexpr int tracks=16,master=16,lanes=17;   // the master lane runs the locks of the shared pages
    struct Next { int ticks,step,cycle; bool wraps,change; };   // wraps: all tracks start again there; change: another pattern may start by then
    void start(double at){at_=at;since_=total_=0;fresh_=true;step_.fill(-1);cycle_.fill(-1);left_.fill(0);}
    int step(int lane)const{return step_[lane];}
    int cycle(int lane)const{return cycle_[lane];}
    // Time of the tick that comes next, in the unit of `length`: the time a sixteenth takes.
    double due(double length,const Timing& t)const{return time(0,length,t,restarts(t));}
    double time(int ticks,double length,const Timing& t,bool straight=false)const{
        const int at=since_+ticks;
        return at_+((straight?at/double(ticks_per_step):swung(at,t.swing))-since_/ticks_per_step)*length;
    }
    bool change_point(const Timing& t)const{
        if(fresh_)return false;
        return t.per_track&&t.change?total_%(t.change*ticks_per_step)==0:restarts(t);
    }
    // Moves the lanes that have a step at this tick; one bit for each.
    unsigned arrive(double length,const Timing& t){
        const bool again=restarts(t);
        unsigned mask=0;
        if(again){at_=time(0,length,t,true);since_=0;}
        if(!t.per_track){
            if(!fresh_&&left_[master])return 0;
            const int step=again||fresh_||step_[master]+1>=t.length?0:step_[master]+1,cycle=cycle_[master]+(step==0);
            step_.fill(step);cycle_.fill(cycle);left_.fill(speed_ticks[t.speed]);mask=(1u<<lanes)-1;
        }else for(int l=0;l<lanes;++l){
            if(!again&&!fresh_&&left_[l]>0)continue;
            step_[l]=again||fresh_||step_[l]+1>=length_of(l,t)?0:step_[l]+1;cycle_[l]+=step_[l]==0;
            left_[l]=ticks_of(l,t);mask|=1u<<l;
        }
        fresh_=false;
        return mask;
    }
    // After arrive(): the step that follows on a lane.
    Next next(int l,const Timing& t)const{
        Next n{left_[l],step_[l]+1,cycle_[l],false,false};
        if(!t.per_track){
            if(n.step>=t.length){n.step=0;++n.cycle;n.wraps=n.change=true;}
            return n;
        }
        const int reset=until_reset(t);
        if(reset<=n.ticks){n.ticks=reset;n.step=0;n.wraps=true;}
        else if(n.step>=length_of(l,t))n.step=0;
        if(n.step==0)++n.cycle;
        n.change=t.change?t.change*ticks_per_step-total_%(t.change*ticks_per_step)<=n.ticks:n.wraps;
        return n;
    }
    // From that step to the one after it.
    int after(int l,const Next& n,const Timing& t)const{
        const int own=ticks_of(l,t);
        if(!t.per_track||!t.reset)return own;
        return std::min(own,n.wraps?t.reset*ticks_per_step:std::max(1,until_reset(t)-n.ticks));
    }
    void advance(double length){
        ++total_;++since_;for(int& n:left_)--n;
        if(since_%ticks_per_step==0)at_+=length;
    }
    static int ticks_of(int l,const Timing& t){return !t.per_track?speed_ticks[t.speed]:l==master?ticks_per_step:speed_ticks[t.track_speed[l]];}
    static int length_of(int l,const Timing& t){return !t.per_track?t.length:l==master?(t.reset?std::min(t.reset,max_steps):max_steps):t.track_length[l];}
private:
    double at_=0;               // when the sixteenth of the coming tick began, without swing
    int since_=0,total_=0;      // ticks since all tracks started together, and since the pattern started
    bool fresh_=true;
    std::array<int,lanes> step_{},cycle_{},left_{};
    // In sixteenths. Every second one is late; what lies between moves along.
    static double swung(int ticks,int swing){
        const int u=ticks%(2*ticks_per_step);const double s=swing/50.0;
        return ticks/(2*ticks_per_step)*2+(u<ticks_per_step?u*s/ticks_per_step:s+(u-ticks_per_step)*(2-s)/ticks_per_step);
    }
    bool restarts(const Timing& t)const{
        if(fresh_)return false;
        if(!t.per_track)return left_[master]<=0&&step_[master]+1>=t.length;
        return t.reset&&since_%ticks_per_step==0&&since_>=t.reset*ticks_per_step;
    }
    int until_reset(const Timing& t)const{
        if(!t.reset)return 1<<30;
        const int n=t.reset*ticks_per_step-since_;
        return n>0?n:ticks_per_step-since_%ticks_per_step;      // RESET was made shorter: at the next sixteenth
    }
};
}
