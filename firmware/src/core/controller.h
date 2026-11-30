// SPDX-License-Identifier: MIT
#pragma once
#include "instrument.h"
namespace md {
enum class View { Source=0, Trigger=1, Picker=2, Filter=3, Resonator=4, Amp=5, Fx=6, Lfo1=7, Lfo2=8, Mixer1=9, Mixer2=10, Master=11, Compressor=12, Delay=13, Reverb=14 };
enum class Button { Play, Stop, Record, Track, Shift, Source, Trigger, Step0, Yes=23, No, Up, Down, Left, Right, Setting, Filter, Amp, Fx, Mod };
enum class Window { None, Mute, Storage, Notice };
struct StorageRequest { StorageAction action=StorageAction::None; int track=0; };
struct ControlView { int recording, selected, view, edit_step, page, changed, folder, cursor, family, column, window, pending; };
// Control-owner module. Time is supplied by the host in monotonic seconds.
// Session lifecycle/sequence deduplication belongs to transport; musical gestures live here.
class Controller {
    struct Hold { bool down=false, edited=false, selection=false; int track=0; double time=0; unsigned order=0; };
    std::array<std::array<Hold,34>,16> holds_{};
    struct EncoderGesture { EncoderDivider divider; int control=-1,track=-1,page=-1; unsigned steps=0; };
    std::array<EncoderGesture,16> encoder_gestures_{};
    Instrument& instrument_;
    bool recording_=false;
    int selected_=0,changed_=255;
    int folder_=0,cursor_=0,family_=0,column_=0;
    Window window_=Window::None;
    int window_owner_=-1;
    std::array<unsigned,16> pending_{};
    StorageRequest storage_request_{};
    int storage_cursor_=0,notice_=0;
    bool storage_confirm_=false;
    bool request_storage(StorageAction action){
        if(storage_request_.action!=StorageAction::None)return false;
        storage_request_={action,selected_};
        for(auto& hs:holds_)for(auto& h:hs)if(h.down)h.edited=true;
        return true;
    }
    std::array<View,16> filter_origin_{};
    std::array<View,16> fx_origin_{},mod_origin_{};
    View page_=View::Source;
    double changed_until_=0;
    unsigned order_=0;
    bool has_window(int session) const {return window_!=Window::None && window_owner_==session;}
    void close_window(){
        pending_.fill(0);window_=Window::None;window_owner_=-1;encoder_gestures_={};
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
        encoder_gestures_={};
        InstrumentSnapshot state;instrument_.snapshot(state);
        int machine=state.tracks[selected_].machine;
        folder_=(mono_models[machine]>=0 || machine==2 || machine==bohm_index)?1:0;family_=0;cursor_=0;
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
    StorageRequest take_storage_request(){auto r=storage_request_;storage_request_={};return r;}
    void storage_notice(int session,int code){close_window();window_=Window::Notice;window_owner_=session;notice_=code;}
    void release(int session){ if(session>=0 && session<16){holds_[session]={};pending_[session]=0;encoder_gestures_[session]={};if(window_owner_==session)close_window();} }
    bool button(int session,Button button,bool down,double now) {
        int id=int(button);if(session<0||session>=16||id<0||id>=34)return false;
        auto& holds=holds_[session];auto& h=holds[id];
        if(down) {
            if(h.down)return true;
            if(has_window(session)&&window_==Window::Notice)close_window();
            h={true,false,false,selected_,now,++order_};
            if(button==Button::Play)return instrument_.input({CommandKind::Play});
            if(button==Button::Stop)return instrument_.input({CommandKind::Stop});
            if(button==Button::Track && holds[int(Button::Shift)].down){open_mute(session);return true;}
            if(id>=7 && id<23 && ((has_window(session)&&window_==Window::Mute) || (!has_window(session)&&holds[int(Button::Shift)].down))){
                h.edited=h.selection=true;int track=id-7;
                if(has_window(session) && holds[int(Button::Shift)].down){pending_[session]^=1u<<track;return true;}
                return instrument_.input({CommandKind::Mute,track});
            }
            if(has_window(session)){
                h.edited=true;
                if(window_==Window::Storage){
                    if(button==Button::No){if(storage_confirm_)storage_confirm_=false;else close_window();}
                    if(!storage_confirm_){if(button==Button::Up)storage_cursor_=std::max(0,storage_cursor_-1);if(button==Button::Down)storage_cursor_=std::min(5,storage_cursor_+1);}
                    if(button==Button::Yes){if(storage_confirm_)return request_storage(static_cast<StorageAction>(int(StorageAction::SaveWhole)+storage_cursor_));storage_confirm_=true;}
                }else if(button==Button::No||button==Button::Yes)close_window();
                return true;
            }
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
            if(button==Button::Setting){
                if(holds[int(Button::Shift)].down)return request_storage(StorageAction::SaveWhole);
                close_window();window_=Window::Storage;window_owner_=session;storage_cursor_=0;storage_confirm_=false;
                for(auto& hs:holds_)for(auto& held:hs)if(held.down)held.edited=true;
                return true;
            }
            if(button==Button::Yes||button==Button::No){
                if(holds[int(Button::Shift)].down)return request_storage(button==Button::Yes?StorageAction::TempSave:StorageAction::TempReload);
                if(button==Button::No){
                    if(holds[int(Button::Track)].down)for(int t=0;t<16;++t)if(holds[7+t].down)return request_storage(StorageAction::ReloadPreset);
                    if(holds[int(Button::Source)].down)return request_storage(StorageAction::ReloadSource);
                    if(holds[int(Button::Trigger)].down)return request_storage(StorageAction::ReloadTrigger);
                    if(holds[int(Button::Fx)].down){page_=fx_origin_[session];return request_storage(page_==View::Delay?StorageAction::ReloadDelay:page_==View::Reverb?StorageAction::ReloadReverb:StorageAction::ReloadFx);}
                    if(holds[int(Button::Mod)].down){page_=mod_origin_[session];if(page_==View::Lfo2)return request_storage(StorageAction::ReloadLfo2);if(page_==View::Mixer1||page_==View::Mixer2)return request_storage(StorageAction::ReloadMixer);if(page_==View::Master)return request_storage(StorageAction::ReloadMaster);if(page_==View::Compressor)return request_storage(StorageAction::ReloadCompressor);return request_storage(StorageAction::ReloadLfo1);}
                    if(holds[int(Button::Amp)].down)return request_storage(StorageAction::ReloadAmp);
                    if(holds[int(Button::Filter)].down){page_=filter_origin_[session];if(page_==View::Amp)return request_storage(StorageAction::ReloadAmp);return request_storage(page_==View::Resonator?StorageAction::ReloadResonator:StorageAction::ReloadFilter);}
                }
            }
            if(button==Button::No&&(page_==View::Delay||page_==View::Reverb)){page_=View::Fx;changed_=255;encoder_gestures_={};return true;}
            if((page_==View::Delay||page_==View::Reverb)&&(button==Button::Up||button==Button::Down)){page_=button==Button::Up?View::Delay:View::Reverb;changed_=255;encoder_gestures_={};return true;}
            if(button==Button::Fx){
                fx_origin_[session]=(page_==View::Delay||page_==View::Reverb)?page_:View::Fx;
                if(holds[int(Button::Shift)].down){
                    page_=page_==View::Delay?View::Reverb:View::Delay;
                    changed_=255;encoder_gestures_={};
                }
                else {page_=View::Fx;changed_=255;encoder_gestures_={};}
                return true;
            }
            if(button==Button::Mod){
                bool shift=holds[int(Button::Shift)].down;
                View next_mixer=page_>=View::Mixer1&&page_<View::Compressor?View(int(page_)+1):View::Mixer1;
                mod_origin_[session]=shift?next_mixer:page_>=View::Lfo1&&page_<=View::Compressor?page_:View::Lfo1;
                page_=shift?next_mixer:page_==View::Lfo1?View::Lfo2:View::Lfo1;
                changed_=255;encoder_gestures_={};return true;
            }
            if((page_>=View::Mixer1&&page_<=View::Compressor)&&(button==Button::Up||button==Button::Down)){page_=View(std::clamp(int(page_)+(button==Button::Down?1:-1),int(View::Mixer1),int(View::Compressor)));changed_=255;encoder_gestures_={};return true;}
            if(button==Button::Amp){page_=View::Amp;changed_=255;encoder_gestures_={};}
            if(button==Button::Filter){filter_origin_[session]=page_;page_=holds[int(Button::Shift)].down?View::Amp:page_==View::Filter?View::Resonator:View::Filter;changed_=255;encoder_gestures_={};}
            if(button==Button::Source||button==Button::Trigger){page_=button==Button::Source?View::Source:View::Trigger;changed_=255;encoder_gestures_={};}
            if(button==Button::Record){recording_=!recording_;encoder_gestures_={};for(auto& session_holds:holds_)for(int i=7;i<23;++i)session_holds[i]={};}
            if(id>=7 && id<23) {
                int step=id-7;
                if(!recording_||holds[int(Button::Track)].down){if(step<track_count)selected_=step;h.edited=h.selection=true;encoder_gestures_={};}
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
        if(!delta)return true;
        if(has_window(session)&&window_==Window::Notice)close_window();
        if(has_window(session)){
            if(window_==Window::Storage&&control==8&&!storage_confirm_)storage_cursor_=std::clamp(storage_cursor_+(delta>0?1:-1),0,5);
            return true;
        }
        if(page_==View::Picker){if(control==8)move(delta>0?1:-1);return true;}
        int value=delta>0?1:0;
        bool mixer=page_==View::Mixer1||page_==View::Mixer2;
        bool send=page_==View::Delay||page_==View::Reverb;
        bool master=page_==View::Master||page_==View::Compressor||send;
        if(control==8&&(mixer||master)){changed_=255;return instrument_.input({CommandKind::MasterBase,0,0,send?(page_==View::Delay?23:31):0,value});}
        if(control==8)return instrument_.input({CommandKind::Tempo,0,0,0,value});
        if(page_==View::Trigger && control>=4)return true;
        bool fx=page_==View::Filter||page_==View::Resonator||page_==View::Amp||page_==View::Fx||page_==View::Lfo1||page_==View::Lfo2||mixer;
        int encoded=master?(page_==View::Delay?16:page_==View::Reverb?24:page_==View::Compressor?8:0)+control:mixer?48:page_==View::Fx?24+track_fx_controls[control]:page_==View::Lfo1?32+control:page_==View::Lfo2?40+control:page_==View::Amp?amp_controls[control]+16:page_==View::Filter?filter_controls[control]:fx?resonator_controls[control]+8:control;
        if((page_==View::Fx&&control>=7)||(page_==View::Master&&control>=4))return true;
        int edit_track=mixer?(page_==View::Mixer2?8:0)+control:selected_;
        auto& holds=holds_[session];if(page_==View::Amp&&control==4&&holds[int(Button::Shift)].down)value+=2;bool edited=false;
        unsigned steps=0;
        if(recording_&&!holds[int(Button::Track)].down)for(int s=0;s<step_count;++s)
            if(holds[7+s].down&&!holds[7+s].selection){steps|=1u<<s;holds[7+s].edited=true;}
        auto& gesture=encoder_gestures_[session];
        if(gesture.control!=control||gesture.track!=edit_track||gesture.page!=int(page_)||gesture.steps!=steps)
            gesture={EncoderDivider{},control,edit_track,int(page_),steps};
        int divisor=master?encoder_divisor(master_min(encoded/8,encoded%8),master_max(encoded/8,encoded%8)):fx?encoder_divisor(fx_min(encoded/8,encoded%8),fx_max(encoded/8,encoded%8)):1;
        if(!gesture.divider.step(delta>0?1:-1,divisor))return true;
        if(recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){auto& h=holds[7+s];if(h.down && !h.selection){h.edited=true;edited=true;if(!instrument_.input({master?CommandKind::MasterLock:fx?CommandKind::FxLock:page_==View::Trigger?CommandKind::TriggerLock:CommandKind::SourceLock,mixer?edit_track:h.track,s,encoded,value}))return false;}}
        if(!edited && !instrument_.input({master?CommandKind::MasterBase:fx?CommandKind::FxBase:page_==View::Trigger?CommandKind::TriggerBase:CommandKind::SourceBase,edit_track,0,encoded,value}))return false;
        changed_=control;changed_until_=now+2;return true;
    }
    ControlView view(int session,double now) const {
        ControlView v{recording_,selected_,selected_,-1,int(page_),now<changed_until_?changed_:255,folder_,cursor_,family_,column_,has_window(session)?int(window_):0,0};
        if(has_window(session))v.pending=window_==Window::Mute?int(pending_[session]):window_==Window::Storage?storage_cursor_+(storage_confirm_?8:0):notice_;
        if(session<0||session>=16)return v;
        const auto& holds=holds_[session];unsigned order=0;
        if(!has_window(session) && page_!=View::Picker && recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){const auto& h=holds[7+s];if(h.down && !h.selection && h.order>order){order=h.order;v.view=h.track;v.edit_step=s;}}
        return v;
    }
};
}
