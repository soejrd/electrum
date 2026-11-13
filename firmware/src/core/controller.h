// SPDX-License-Identifier: MIT
#pragma once
#include "instrument.h"
namespace md {
enum class View { Source=0, Trigger=1, Picker=2 };
enum class Button { Play, Stop, Record, Track, Shift, Source, Trigger, Step0, Yes=23, No, Up, Down, Left, Right };
enum class Window { None, Mute };
struct ControlView { int recording, selected, view, edit_step, page, changed, folder, cursor, family, column, window, pending; };
// Control-owner module. Time is supplied by the host in monotonic seconds.
// Session lifecycle/sequence deduplication belongs to transport; musical gestures live here.
class Controller {
    struct Hold { bool down=false, edited=false, selection=false; int track=0; double time=0; unsigned order=0; };
    std::array<std::array<Hold,29>,16> holds_{};
    Instrument& instrument_;
    bool recording_=false;
    int selected_=0,changed_=255;
    int folder_=0,cursor_=0,family_=0,column_=0;
    Window window_=Window::None;
    int window_owner_=-1;
    std::array<unsigned,16> pending_{};
    View page_=View::Source;
    double changed_until_=0;
    unsigned order_=0;
    bool has_window(int session) const {return window_!=Window::None && window_owner_==session;}
    void close_window(){
        pending_.fill(0);window_=Window::None;window_owner_=-1;
    }
    void open_mute(int session){
        close_window();window_=Window::Mute;window_owner_=session;
        // A hold begun on the base view must not finish as a tap through a modal.
        for(auto& h:holds_[session])h.edited=true;
    }
    static const char* family_name(int family){return family==0?"TRX":family==1?"EFM":"PI";}
    int family_count() const {int n=0;for(int i:md_indices)if(!std::strncmp(machine_names[i],family_name(family_),std::strlen(family_name(family_))))++n;return n;}
    int machine_index() const {int row=0;for(int i:md_indices)if(!std::strncmp(machine_names[i],family_name(family_),std::strlen(family_name(family_)))){if(row++==cursor_)return i;}return 0;}
    void open_picker(){
        InstrumentSnapshot state;instrument_.snapshot(state);
        int machine=state.tracks[selected_].machine;
        folder_=(mono_models[machine]>=0 || machine==2)?1:0;family_=0;cursor_=0;
        if(folder_==0){
            const char* name=machine_names[machine];
            family_=!std::strncmp(name,"TRX",3)?0:!std::strncmp(name,"EFM",3)?1:2;
            int row=0;for(int index:md_indices)if(!std::strncmp(machine_names[index],family_name(family_),std::strlen(family_name(family_)))){if(index==machine)cursor_=row;++row;}
        }
        if(folder_==1)for(int i=0;i<m2k_count;i++)if(m2k_indices[i]==machine)cursor_=i;
        column_=folder_==0?2:1;page_=View::Picker;changed_=255;
        for(auto& session_holds:holds_)for(int i=7;i<23;++i)session_holds[i]={};
    }
    void move(int delta){
        if(column_==0){folder_=std::clamp(folder_+delta,0,1);cursor_=0;return;}
        if(folder_==0 && column_==1){
            const char* role=std::strchr(machine_names[machine_index()],'_')+1;
            family_=std::clamp(family_+delta,0,2);cursor_=0;int row=0;
            for(int i:md_indices)if(!std::strncmp(machine_names[i],family_name(family_),std::strlen(family_name(family_)))){if(!std::strcmp(std::strchr(machine_names[i],'_')+1,role))cursor_=row;++row;}
        }else cursor_=std::clamp(cursor_+delta,0,(folder_<0?2:folder_==0?family_count():m2k_count)-1);
    }
public:
    explicit Controller(Instrument& instrument):instrument_(instrument){}
    void release(int session){ if(session>=0 && session<16){holds_[session]={};pending_[session]=0;if(window_owner_==session)close_window();} }
    bool button(int session,Button button,bool down,double now) {
        int id=int(button);if(session<0||session>=16||id<0||id>=29)return false;
        auto& holds=holds_[session];auto& h=holds[id];
        if(down) {
            if(h.down)return true;
            h={true,false,false,selected_,now,++order_};
            if(button==Button::Play)return instrument_.input({CommandKind::Play});
            if(button==Button::Stop)return instrument_.input({CommandKind::Stop});
            if(button==Button::Track && holds[int(Button::Shift)].down){open_mute(session);return true;}
            if(id>=7 && id<23 && (has_window(session) || holds[int(Button::Shift)].down)){
                h.edited=h.selection=true;int track=id-7;
                if(has_window(session) && holds[int(Button::Shift)].down){pending_[session]^=1u<<track;return true;}
                return instrument_.input({CommandKind::Mute,track});
            }
            if(has_window(session)){if(button==Button::No){close_window();}return true;}
            if(button==Button::Source && holds[int(Button::Shift)].down){open_picker();return true;}
            if(page_==View::Picker){
                if(button==Button::Up)move(-1);
                if(button==Button::Down)move(1);
                int last=folder_==0?2:1;
                if(button==Button::Left)column_=std::max(0,column_-1);
                if(button==Button::No){if(column_==0)page_=View::Source;else --column_;}
                if(button==Button::Right)column_=std::min(last,column_+1);
                if(button==Button::Yes){
                    if(!instrument_.input({CommandKind::AssignMachine,selected_,0,0,folder_==0?machine_index():m2k_indices[cursor_]}))return false;page_=View::Source;
                }
                return true;
            }
            if(button==Button::Source||button==Button::Trigger){page_=button==Button::Source?View::Source:View::Trigger;changed_=255;}
            if(button==Button::Record){recording_=!recording_;for(auto& session_holds:holds_)for(int i=7;i<23;++i)session_holds[i]={};}
            if(id>=7 && id<23) {
                int step=id-7;
                if(!recording_||holds[int(Button::Track)].down){if(step<track_count)selected_=step;h.edited=h.selection=true;}
            }
        } else {
            auto previous=h;h={};
            if(button==Button::Shift && pending_[session]){
                unsigned mask=pending_[session];pending_[session]=0;
                return instrument_.input({CommandKind::ToggleMuteMask,0,0,0,int(mask)});
            }
            if(previous.down && recording_ && id>=7 && id<23 && page_!=View::Picker && !previous.edited && now-previous.time<.5)return instrument_.input({CommandKind::ToggleStep,previous.track,id-7});
        }
        return true;
    }
    bool encoder(int session,int control,int delta,double now) {
        if(session<0||session>=16||control<0||control>8)return false;
        if(has_window(session))return true;
        if(page_==View::Picker){if(control==8)move(delta>0?1:-1);return true;}
        int value=delta>0?1:0;
        if(control==8)return instrument_.input({CommandKind::Tempo,0,0,0,value});
        if(page_==View::Trigger && control>=4)return true;
        auto& holds=holds_[session];bool edited=false;
        if(recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){auto& h=holds[7+s];if(h.down && !h.selection){h.edited=true;edited=true;if(!instrument_.input({page_==View::Trigger?CommandKind::TriggerLock:CommandKind::SourceLock,h.track,s,control,value}))return false;}}
        if(!edited && !instrument_.input({page_==View::Trigger?CommandKind::TriggerBase:CommandKind::SourceBase,selected_,0,control,value}))return false;
        changed_=control;changed_until_=now+2;return true;
    }
    ControlView view(int session,double now) const {
        ControlView v{recording_,selected_,selected_,-1,int(page_),now<changed_until_?changed_:255,folder_,cursor_,family_,column_,has_window(session)?int(window_):0,0};
        if(has_window(session))v.pending=int(pending_[session]);
        if(session<0||session>=16)return v;
        const auto& holds=holds_[session];unsigned order=0;
        if(!has_window(session) && page_!=View::Picker && recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){const auto& h=holds[7+s];if(h.down && !h.selection && h.order>order){order=h.order;v.view=h.track;v.edit_step=s;}}
        return v;
    }
};
}
