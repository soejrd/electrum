// SPDX-License-Identifier: MIT
#pragma once
#include "instrument.h"
namespace md {
enum class View { Source=0, Trigger=1 };
enum class Button { Play, Stop, Record, Track, Shift, Source, Trigger, Step0 };
struct ControlView { int recording, selected, view, edit_step, page, changed; };
// Control-owner module. Time is supplied by the host in monotonic seconds.
// Session lifecycle/sequence deduplication belongs to transport; musical gestures live here.
class Controller {
    struct Hold { bool down=false, edited=false, selection=false; int track=0; double time=0; unsigned order=0; };
    std::array<std::array<Hold,23>,16> holds_{};
    Instrument& instrument_;
    bool recording_=false;
    int selected_=0,changed_=255;
    View page_=View::Source;
    double changed_until_=0;
    unsigned order_=0;
public:
    explicit Controller(Instrument& instrument):instrument_(instrument){}
    void release(int session){ if(session>=0 && session<16)holds_[session]={}; }
    bool button(int session,Button button,bool down,double now) {
        int id=int(button);if(session<0||session>=16||id<0||id>=23)return false;
        auto& holds=holds_[session];auto& h=holds[id];
        if(down) {
            if(h.down)return true;
            h={true,false,false,selected_,now,++order_};
            if(button==Button::Play)return instrument_.input({CommandKind::Play});
            if(button==Button::Stop)return instrument_.input({CommandKind::Stop});
            if(button==Button::Source||button==Button::Trigger){page_=button==Button::Source?View::Source:View::Trigger;changed_=255;}
            if(button==Button::Record){recording_=!recording_;for(auto& session_holds:holds_)for(int i=7;i<23;++i)session_holds[i]={};}
            if(id>=7) {
                int step=id-7;
                if(holds[int(Button::Shift)].down && holds[int(Button::Track)].down){h.edited=h.selection=true;if(step<track_count)return instrument_.input({CommandKind::Mute,step});}
                else if(!recording_||holds[int(Button::Track)].down){if(step<track_count)selected_=step;h.edited=h.selection=true;}
            }
        } else {
            auto previous=h;h={};
            if(previous.down && recording_ && id>=7 && !previous.edited && now-previous.time<.5)return instrument_.input({CommandKind::ToggleStep,previous.track,id-7});
        }
        return true;
    }
    bool encoder(int session,int control,int delta,double now) {
        if(session<0||session>=16||control<0||control>8)return false;
        int value=delta>0?1:0;
        if(control==8)return instrument_.input({CommandKind::Tempo,0,0,0,value});
        if(page_==View::Trigger && control>=4)return true;
        auto& holds=holds_[session];bool edited=false;
        if(recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){auto& h=holds[7+s];if(h.down && !h.selection){h.edited=true;edited=true;if(!instrument_.input({page_==View::Trigger?CommandKind::TriggerLock:CommandKind::SourceLock,h.track,s,control,value}))return false;}}
        if(!edited && !instrument_.input({page_==View::Trigger?CommandKind::TriggerBase:CommandKind::SourceBase,selected_,0,control,value}))return false;
        changed_=control;changed_until_=now+2;return true;
    }
    ControlView view(int session,double now) const {
        ControlView v{recording_,selected_,selected_,-1,int(page_),now<changed_until_?changed_:255};
        if(session<0||session>=16)return v;
        const auto& holds=holds_[session];unsigned order=0;
        if(recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){const auto& h=holds[7+s];if(h.down && !h.selection && h.order>order){order=h.order;v.view=h.track;v.edit_step=s;}}
        return v;
    }
};
}
