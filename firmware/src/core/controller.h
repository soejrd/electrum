// SPDX-License-Identifier: MIT
#pragma once
#include <cctype>
#include "instrument.h"
#include "seq_editor.h"
#include "ui_catalog.h"
namespace md {
enum class View { Source=0, Trigger=1, Picker=2, Filter=3, Resonator=4, Amp=5, Fx=6, Lfo1=7, Lfo2=8, Mixer1=9, Mixer2=10, Master=11, Compressor=12, Delay=13, Reverb=14, Seq=15, Boot=16, Settings=17 };
enum class Button { Play, Stop, Record, Track, Shift, Source, Trigger, Step0, Yes=23, No, Up, Down, Left, Right, Setting, Filter, Amp, Fx, Mod, EncA=34, Perform=42, Fill=43 };   // EncA..EncA+7: encoder pushes
enum class Window { None, Mute, Storage, Notice, Accent, Slide };
struct StorageRequest { StorageAction action=StorageAction::None; int track=0; };
// Picker: folder = bit0 style (TABS/CAROUSEL) + bit1 sort (SOUND/ENGINE), cursor = catalog index under the cursor, family = catalog index
// before the last move, column = time since that move in 10 ms (255 settled).
struct ControlView { int recording, selected, view, edit_step, page, changed, folder, cursor, family, column, window, pending;
    int seq_mode, seq_sel, seq_live, seq_pick, seq_folder, seq_item, seq_column, seq_value0, seq_value1, seq_value2, seq_value3, toast, toast_age;
    int win_scope, win_track, win_cursor, win_level, win_steps, win_own, win_age, win_v[16];
    int pick_flash, boot_ms, set_screen, set_cursor, set_first, set_confirm, set_ok, set_picker, set_boot, name[12], name_spin, name_spin_age, name_scramble_age;
    int set_display, set_saver, set_leds, set_colours, slide_dir, slide_age, slide_screen, slide_cursor, slide_first, mute_mode; };   // ACCENT / SLIDE window
// Control-owner module. Time is supplied by the host in monotonic seconds.
// Session lifecycle/sequence deduplication belongs to transport; musical gestures live here.
// I is the instrument: input(Command) and look(), the current InstrumentSnapshot by
// value (desktop) or by reference (Seed, where a copy would not fit on the stack).
template<class I> class BasicController {
    struct Hold { bool down=false, edited=false, selection=false; int track=0; double time=0; unsigned order=0; };
    std::array<std::array<Hold,44>,16> holds_{};
    struct EncoderGesture { EncoderDivider divider; int control=-1,track=-1,page=-1; unsigned steps=0; };
    std::array<EncoderGesture,16> encoder_gestures_{};
    I& instrument_;
    bool recording_=false;
    int selected_=0,changed_=255;
    // Machine picker: strip position by catalog index (ui_catalog.h). Style and boot animation are SETTINGS > SYSTEM options.
    int pick_sort_=0,pick_cursor_=0,pick_prev_=0,picker_style_=0;double pick_moved_=-1e9,pick_flash_=-1e9;
    bool boot_anim_=true;double boot_start_=-1e9;View boot_return_=View::Source;
    // SETTINGS: screen 0 root, 1 PATTERN, 2 SYSTEM, 3 RENAME.
    int set_screen_=0,set_cursor_=0,set_first_=0,set_ok_=0;bool set_confirm_=false;View set_return_=View::Source;
    // SYSTEM rows: DISPLAY, SCREEN SAVER, LEDS, COLOURS, PICKER, BOOT ANIM, VERSION. The first four are the panel's look
    // (display level 0..9, saver 0 OFF/1/5/15 MIN, LED level 0..9, LED colours 0..7): the panel applies and keeps them.
    static constexpr int system_rows=7;
    int look_display_=4,look_saver_=0,look_leds_=4,look_colours_=0;
    // Slide between levels: 1 deeper, 2 back, from the screen/cursor/first row left at slide_time_.
    int slide_dir_=0,slide_screen_=0,slide_cursor_=0,slide_first_=0;double slide_time_=-1e9;
    std::array<char,ui::name_length> name_{};int name_spin_=0;double name_spin_time_=-1e9,name_scramble_time_=-1e9;unsigned name_seed_=0x2545F491u;
    int ui_toast_=0;double ui_toast_time_=-1e9,last_now_=0;   // last_now_: host clock of the latest button/encoder (storage results follow one)
    static constexpr double boot_seconds=1.73;
    void toast(int id,double now){ui_toast_=id;ui_toast_time_=now;}
    Window window_=Window::None;
    int window_owner_=-1;
    std::array<unsigned,16> pending_{};
    // MUTE: 0 global (project), 1 pattern; the last used one opens first and is what SHIFT+TRIG toggles.
    int mute_mode_=0;double mute_opened_=-1e9;
    static constexpr double double_press=.35;
    StorageRequest storage_request_{};
    bool request_storage(StorageAction action){
        if(storage_request_.action!=StorageAction::None)return false;
        storage_request_={action,selected_};
        for(auto& hs:holds_)for(auto& h:hs)if(h.down)h.edited=true;
        return true;
    }
    std::array<View,16> filter_origin_{};
    std::array<View,16> fx_origin_{},mod_origin_{};
    View page_=View::Source;
    // SEQ page: the editor owns the generator state; steps are written to the selected track as SetStep commands.
    // ACCENT / SLIDE windows: scope 0 = ALL pattern, 1 = one track's own pattern.
    int win_scope_=0,win_track_=0,win_cursor_=0;double win_flash_=-1e9;
    // One clipboard for both windows. Repeating a paste or clear right away undoes it, as on the Machinedrum.
    bool clip_full_=false;int clip_mask_=0;
    struct WinUndo{Button op=Button::Record;int scope=0,track=0,mask=0;bool own=false;} win_undo_{};   // op Record: nothing to undo
    bool window_edit(Button op,double now){
        bool accent=window_==Window::Accent;const auto& st=instrument_.look();const auto& a=accent?st.accent:st.slide;
        int track=win_scope_?win_track_:0,control=(accent?0:2)+win_scope_;
        bool own=win_scope_&&(a[1]>>track&1);int mask=own?a[2+track]:a[0];
        if(op==Button::Record){clip_full_=true;clip_mask_=mask;toast(16,now);return true;}
        if(win_undo_.op==op&&win_undo_.scope==win_scope_&&win_undo_.track==track){
            Command back=win_scope_&&!win_undo_.own?Command{CommandKind::Flag,track,0,accent?4:5,1}:Command{CommandKind::FlagMask,track,0,control,win_undo_.mask};
            if(!instrument_.input(back))return false;
            win_undo_={};toast(4,now);return true;
        }
        if(op==Button::Stop&&!clip_full_){toast(18,now);return true;}
        if(!instrument_.input({CommandKind::FlagMask,track,0,control,op==Button::Stop?clip_mask_:0}))return false;
        win_undo_={op,win_scope_,track,mask,own};toast(op==Button::Stop?17:5,now);return true;
    }
    // First locked value of a step in the order the engine edits it: source, filter, resonator, amp, then the FX/LFO/level pages.
    static int first_lock(const StepSnapshot& s){
        for(int k=0;k<8;++k)if(s.source_locks[k]>=0)return s.source_locks[k];
        for(int k=0;k<8;++k)if(s.filter_locks[k]>=0)return s.filter_locks[k];
        for(int k=0;k<8;++k)if(s.resonator_locks[k]>=0)return s.resonator_locks[k];
        for(int k=0;k<8;++k)if(s.amp_locks[k]>=0)return s.amp_locks[k];
        for(int p=0;p<4;++p)for(int k=0;k<8;++k)if(s.extra_locks[p][k]>=0)return s.extra_locks[p][k];
        return -1;
    }
    seq::Editor seq_;int seq_track_=-1;seq::Steps seq_sent_{};View seq_return_=View::Source;
    void seq_load(){
        const auto& state=instrument_.look();const auto& track=state.tracks[selected_];seq::Steps steps{};
        for(int j=0;j<step_count;++j){int lock=track.steps[j].trigger_locks[1];int vel=lock>=0?lock:track.trigger_base[1];steps[j]=track.steps[j].trig?std::max(1,vel):0;}
        seq_.load(steps);seq_sent_=steps;seq_track_=selected_;
    }
    void seq_sync(){if(seq_track_!=selected_)seq_load();}
    void seq_apply(){
        const auto& cur=seq_.steps();
        for(int j=0;j<step_count;++j)if(cur[j]!=seq_sent_[j]&&instrument_.input({CommandKind::SetStep,selected_,j,cur[j]>0,cur[j]}))seq_sent_[j]=cur[j];
    }
    double changed_until_=0;
    unsigned order_=0;
    bool has_window(int session) const {return window_!=Window::None && window_owner_==session;}
    void close_window(){
        pending_.fill(0);window_=Window::None;window_owner_=-1;encoder_gestures_={};win_undo_={};
    }
    void open_mute(int session){
        close_window();window_=Window::Mute;window_owner_=session;
        // A hold begun on the base view must not finish as a tap through a modal.
        for(auto& h:holds_[session])h.edited=true;
    }
    void open_picker(){
        encoder_gestures_={};
        const auto& state=instrument_.look();
        pick_cursor_=pick_prev_=state.tracks[selected_].machine;pick_moved_=pick_flash_=-1e9;
        page_=View::Picker;changed_=255;
        for(auto& session_holds:holds_)for(int i=7;i<23;++i)session_holds[i]={};
    }
    void pick_to(int machine,double now){if(machine!=pick_cursor_){pick_prev_=pick_cursor_;pick_cursor_=machine;pick_moved_=now;}}
    // TABS: up/down and the encoder move inside the tab, left/right change tab (wrapping). CAROUSEL: up/down and the encoder run
    // through the whole strip, left/right jump a tab. Changing tab lands on the track's machine when it is in that tab.
    void pick_move(int delta,double now){
        auto L=ui::strip(pick_sort_);int pos=std::max(0,L.position(pick_cursor_));
        if(picker_style_==1){pick_to(L.items[std::clamp(pos+delta,0,L.count-1)],now);return;}
        int tab=ui::tab_of(pick_cursor_,pick_sort_),k=pos+delta;
        if(k>=0&&k<L.count&&ui::tab_of(L.items[k],pick_sort_)==tab)pick_to(L.items[k],now);
    }
    void pick_tab(int delta,double now){
        auto L=ui::strip(pick_sort_);int tabs=ui::tab_counts[pick_sort_],tab=ui::tab_of(pick_cursor_,pick_sort_);
        int next=picker_style_==1?std::clamp(tab+delta,0,tabs-1):(tab+delta+tabs)%tabs;
        if(next==tab)return;
        const auto& state=instrument_.look();int assigned=state.tracks[selected_].machine;
        if(ui::tab_of(assigned,pick_sort_)==next){pick_to(assigned,now);return;}
        for(int i=0;i<L.count;++i)if(ui::tab_of(L.items[i],pick_sort_)==next){pick_to(L.items[i],now);return;}
    }
    bool picker_button(Button button,bool shift,double now){
        if(button==Button::Up)pick_move(-1,now);
        if(button==Button::Down)pick_move(1,now);
        if(button==Button::Left)pick_tab(-1,now);
        if(button==Button::Right)pick_tab(1,now);
        if(button==Button::No){page_=View::Source;changed_=255;}
        if(button==Button::Yes&&shift){pick_sort_^=1;pick_prev_=pick_cursor_;pick_moved_=-1e9;toast(pick_sort_?12:11,now);}
        else if(button==Button::Yes){
            if(!instrument_.input({CommandKind::AssignMachine,selected_,0,0,pick_cursor_}))return false;
            pick_flash_=now;toast(10,now);
        }
        return true;
    }
    // ---- SETTINGS ----
    void open_settings(){set_return_=page_==View::Settings||page_==View::Boot?View::Source:page_;page_=View::Settings;set_screen_=0;set_cursor_=0;set_first_=0;set_confirm_=false;slide_time_=-1e9;changed_=255;encoder_gestures_={};}
    void leave_settings(){page_=set_return_;set_confirm_=false;changed_=255;encoder_gestures_={};}
    void enter(int screen){
        slide_dir_=screen==0?2:1;slide_screen_=set_screen_;slide_cursor_=set_cursor_;slide_first_=set_first_;slide_time_=last_now_;
        set_screen_=screen;set_cursor_=0;set_first_=0;set_confirm_=false;
    }
    void follow(){set_first_=std::clamp(set_first_,std::max(0,set_cursor_-4),set_cursor_);}
    void open_rename(){
        const auto& st=instrument_.look();bool end=false;
        for(int i=0;i<ui::name_length;++i){int c=end?0:st.pattern_name[i];if(!c)end=true;c=std::toupper(c);name_[i]=(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='/'||c==':'?char(c):' ';}
        enter(3);name_scramble_time_=-1e9;name_spin_time_=-1e9;
    }
    static constexpr const char* name_chars=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:";
    void spin(int delta,double now){
        int n=int(std::strlen(name_chars)),i=int(std::strchr(name_chars,name_[set_cursor_])-name_chars);
        name_[set_cursor_]=name_chars[(i+delta+n)%n];name_spin_=delta>0?1:2;name_spin_time_=now;
    }
    bool commit_name(double now){
        int last=-1;for(int i=0;i<ui::name_length;++i)if(name_[i]!=' ')last=i;
        if(last<0){toast(14,now);return true;}
        for(int i=0;i<=last;++i)if(!instrument_.input({CommandKind::NameChar,0,i,0,name_[i]}))return false;
        if(!instrument_.input({CommandKind::NameChar,0,last+1,0,0}))return false;
        toast(13,now);enter(0);set_cursor_=1;return true;
    }
    void option(int row,int delta,double now){
        if(row==0)look_display_=std::clamp(look_display_+delta,0,9);
        if(row==1)look_saver_=std::clamp(look_saver_+delta,0,3);
        if(row==2)look_leds_=std::clamp(look_leds_+delta,0,9);
        if(row==3)look_colours_=std::clamp(look_colours_+delta,0,7);
        if(row==4)picker_style_=std::clamp(picker_style_+delta,0,1);
        if(row==5)boot_anim_=delta>0;
        (void)now;
    }
    bool settings_button(Button button,bool shift,double now){
        bool up=button==Button::Up,down=button==Button::Down,left=button==Button::Left,right=button==Button::Right,yes=button==Button::Yes,no=button==Button::No;
        if(button==Button::Setting){leave_settings();return true;}
        if(set_screen_==0){
            if(up||down)set_cursor_=std::clamp(set_cursor_+(down?1:-1),0,2);
            if(no||left)leave_settings();
            if(yes||right){if(set_cursor_==0){enter(1);set_cursor_=0;}else if(set_cursor_==1)open_rename();else enter(2);}
        }else if(set_screen_==1){
            if(set_confirm_){
                if(left)set_ok_=0;
                if(right)set_ok_=1;
                if(no)set_confirm_=false;
                if(yes){set_confirm_=false;
                    if(set_ok_){int row=set_cursor_>>1;bool reload=set_cursor_&1;
                        return request_storage(StorageAction(int(reload?StorageAction::ReloadWhole:StorageAction::SaveWhole)+row));}}
                return true;
            }
            int r=set_cursor_>>1,c=set_cursor_&1;
            if(up)r=std::max(0,r-1);
            if(down)r=std::min(2,r+1);
            if(left)c=0;
            if(right)c=1;
            set_cursor_=r*2+c;
            if(no){enter(0);set_cursor_=0;}
            if(yes){set_confirm_=true;set_ok_=0;}
        }else if(set_screen_==2){
            const int last=system_rows-1;
            if(up||down)set_cursor_=std::clamp(set_cursor_+(down?1:-1),0,last);
            if((left||right)&&set_cursor_<last)option(set_cursor_,right?1:-1,now);
            if(yes&&set_cursor_==4)picker_style_^=1;
            if(yes&&set_cursor_==5){if(!boot_anim_)boot_anim_=true;else start_boot(now,View::Settings);}
            if(no||(left&&set_cursor_==last)){enter(0);set_cursor_=2;}
            else follow();
        }else{
            if(left)set_cursor_=std::max(0,set_cursor_-1);
            if(right)set_cursor_=std::min(ui::name_length-1,set_cursor_+1);
            if(up)spin(1,now);
            if(down)spin(-1,now);
            if(yes&&shift){ui::random_name(name_seed_,name_.data());set_cursor_=0;name_scramble_time_=now;}
            else if(yes)return commit_name(now);
            if(no){enter(0);set_cursor_=1;}
        }
        return true;
    }
    void settle_boot(double now){if(page_==View::Boot&&now-boot_start_>=boot_seconds)page_=boot_return_;}
public:
    explicit BasicController(I& instrument):instrument_(instrument){}
    StorageRequest take_storage_request(){auto r=storage_request_;storage_request_={};return r;}
    // Storage results are toasts: 1 saved, 2 reloaded, 3 no saved pattern, 4 storage error. The host passes its clock (seconds).
    void storage_notice(int session,int code){(void)session;if(code>=1&&code<=4)toast(5+code,last_now_);}
    // Power-on (or SETTINGS > SYSTEM > BOOT ANIM preview): BURST runs for boot_seconds or until any button or encoder.
    void start_boot(double now,View back=View::Source){if(!boot_anim_&&back==View::Source)return;boot_return_=back;boot_start_=now;page_=View::Boot;}
    int picker_style() const {return picker_style_;}
    // The panel reports the look it keeps; while SETTINGS is open the controller's own edits win.
    void set_panel_look(int display,int saver,int leds,int colours){
        if(page_==View::Settings)return;
        look_display_=std::clamp(display,0,9);look_saver_=std::clamp(saver,0,3);look_leds_=std::clamp(leds,0,9);look_colours_=std::clamp(colours,0,7);
    }
    void set_picker_style(int style){picker_style_=std::clamp(style,0,1);}
    void release(int session){ if(session>=0 && session<16){holds_[session]={};pending_[session]=0;encoder_gestures_[session]={};if(window_owner_==session)close_window();} }
    bool button(int session,Button button,bool down,double now) {
        int id=int(button);if(session<0||session>=16||id<0||id>=44)return false;
        auto& holds=holds_[session];auto& h=holds[id];
        if(down) {
            if(h.down)return true;
            last_now_=now;settle_boot(now);
            h={true,false,false,selected_,now,++order_};
            if(page_==View::Boot){page_=boot_return_;h.edited=true;return true;}   // any key skips the animation
            if(button==Button::Perform){
                Window kind=holds[int(Button::Shift)].down?Window::Slide:Window::Accent;
                bool same=has_window(session)&&window_==kind;close_window();
                if(!same){window_=kind;window_owner_=session;win_scope_=0;win_track_=selected_;for(auto& held:holds_[session])if(held.down)held.edited=true;}
                h.edited=true;return true;
            }
            if(has_window(session)&&(window_==Window::Accent||window_==Window::Slide)&&holds[int(Button::Shift)].down&&(button==Button::Record||button==Button::Play||button==Button::Stop)){h.edited=true;return window_edit(button,now);}
            if(button==Button::Fill)return instrument_.input({CommandKind::Fill,0,0,0,1});   // FILL is held
            if(button==Button::Play)return instrument_.input({CommandKind::Play});
            if(button==Button::Stop)return instrument_.input({CommandKind::Stop});
            if(button==Button::Track && holds[int(Button::Shift)].down){
                // Twice quickly: the other mode. Otherwise the same keys close the window again.
                bool open=has_window(session)&&window_==Window::Mute;
                if(open&&now-mute_opened_<double_press){mute_mode_^=1;pending_[session]=0;mute_opened_=-1e9;h.edited=true;return true;}
                if(open){close_window();h.edited=true;return true;}
                open_mute(session);mute_opened_=now;return true;
            }
            if(id>=7 && id<23 && ((has_window(session)&&window_==Window::Mute) || (!has_window(session)&&holds[int(Button::Shift)].down))){
                h.edited=h.selection=true;int track=id-7;
                if(has_window(session) && holds[int(Button::Shift)].down){pending_[session]^=1u<<track;return true;}
                return instrument_.input({CommandKind::Mute,track,0,mute_mode_});
            }
            if(has_window(session)&&(window_==Window::Accent||window_==Window::Slide)&&(button==Button::Source||button==Button::Trigger||button==Button::Filter||button==Button::Amp||button==Button::Fx||button==Button::Mod||button==Button::Setting||button==Button::Track))close_window();
            if(has_window(session)){
                h.edited=true;
                if(window_==Window::Accent||window_==Window::Slide){
                    bool accent=window_==Window::Accent;
                    {
                        if(id>=7&&id<23&&holds[int(Button::Shift)].down){win_track_=id-7;win_scope_=1;return true;}   // SHIFT+TRIG picks the track, as on the Machinedrum
                        if(id>=7&&id<23){win_cursor_=id-7;win_undo_={};return instrument_.input({CommandKind::Flag,win_scope_?win_track_:0,id-7,(accent?0:2)+win_scope_,1});}
                        if(button==Button::Left)win_scope_=0;
                        if(button==Button::Right)win_scope_=1;
                        if(win_scope_&&(button==Button::Up||button==Button::Down))win_track_=(win_track_+(button==Button::Up?1:15))%16;
                        if(button==Button::No){
                            const auto& st=instrument_.look();
                            if(holds[int(Button::Shift)].down&&win_scope_&&((accent?st.accent[1]:st.slide[1])>>win_track_&1)){win_undo_={};return instrument_.input({CommandKind::Flag,win_track_,0,accent?4:5,1});}
                            close_window();
                        }
                        return true;
                    }
                }else if(window_==Window::Mute&&(button==Button::Left||button==Button::Right)){mute_mode_=button==Button::Right;pending_[session]=0;}
                else if(button==Button::No||button==Button::Yes)close_window();
                return true;
            }
            if(page_==View::Settings){
                bool page_key=button==Button::Source||button==Button::Trigger||button==Button::Filter||button==Button::Amp||button==Button::Fx||button==Button::Mod;
                if(!page_key){h.edited=true;if(id>=7&&id<23)return true;return settings_button(button,holds[int(Button::Shift)].down,now);}
                leave_settings();
            }
            if(button==Button::Trigger && holds[int(Button::Shift)].down && page_!=View::Picker){
                h.edited=true;encoder_gestures_={};changed_=255;
                if(page_==View::Seq)page_=seq_return_;else{seq_return_=page_;page_=View::Seq;seq_load();}
                return true;
            }
            if(page_==View::Seq && !holds[int(Button::Shift)].down){
                seq_sync();double ms=now*1000;
                if(id>=int(Button::EncA)){h.edited=true;seq_.push(id-int(Button::EncA),ms);return true;}
                if(button==Button::Yes||button==Button::No||button==Button::Up||button==Button::Down||button==Button::Left||button==Button::Right){
                    h.edited=true;
                    if(button==Button::Yes)seq_.yes(ms);else if(button==Button::No)seq_.no(ms);
                    else seq_.arrow(button==Button::Up?0:button==Button::Down?1:button==Button::Left?2:3);
                    seq_apply();return true;
                }
            }
            if(button==Button::Source && holds[int(Button::Shift)].down){open_picker();return true;}
            if(page_==View::Picker){h.edited=true;return picker_button(button,holds[int(Button::Shift)].down,now);}
            if(button==Button::Setting){
                if(holds[int(Button::Shift)].down)return request_storage(StorageAction::SaveWhole);
                close_window();open_settings();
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
            if(button==Button::Fill)return instrument_.input({CommandKind::Fill,0,0,0,0});
            if(button==Button::Shift && pending_[session]){
                unsigned mask=pending_[session];pending_[session]=0;
                return instrument_.input({CommandKind::ToggleMuteMask,0,0,mute_mode_,int(mask)});
            }
            if(previous.down && recording_ && id>=7 && id<23 && page_!=View::Picker && !previous.edited && now-previous.time<.5)return instrument_.input({CommandKind::ToggleStep,previous.track,id-7});
        }
        return true;
    }
    bool encoder(int session,int control,int delta,double now) {
        if(session<0||session>=16||control<0||control>8)return false;
        if(!delta)return true;
        last_now_=now;settle_boot(now);
        if(page_==View::Boot){page_=boot_return_;return true;}
        if(has_window(session)&&(window_==Window::Accent||window_==Window::Slide)){
            if(control==8){
                if(window_==Window::Accent){const auto& st=instrument_.look();win_flash_=now;return instrument_.input({CommandKind::AccentAmount,0,0,0,std::clamp(st.accent_amount+(delta>0?1:-1),0,15)});}
                return true;   // SLIDE has no data control: locks are edited on their own pages
            }
            return true;
        }
        if(has_window(session)){
            return true;
        }
        if(page_==View::Picker){if(control==8)pick_move(delta>0?1:-1,now);return true;}
        if(page_==View::Settings){
            if(control!=8)return true;
            int d=delta>0?1:-1;
            if(set_screen_==0||(set_screen_==1&&!set_confirm_))set_cursor_=std::clamp(set_cursor_+d,0,set_screen_?5:2);
            else if(set_screen_==1)set_ok_=d>0;
            else if(set_screen_==2){if(set_cursor_<system_rows-1)option(set_cursor_,d,now);}
            else spin(d,now);
            return true;
        }
        if(page_==View::Seq&&control<8){seq_sync();seq_.encoder(control,delta>0?1:-1,now*1000);seq_apply();return true;}
        int value=delta>0?1:0;
        bool mixer=page_==View::Mixer1||page_==View::Mixer2;
        bool send=page_==View::Delay||page_==View::Reverb;
        bool master=page_==View::Master||page_==View::Compressor||send;
        if(control==8&&(mixer||master)){changed_=255;return instrument_.input({CommandKind::MasterBase,0,0,send?(page_==View::Delay?23:31):0,value});}
        if(control==8)return instrument_.input({CommandKind::Tempo,0,0,0,value});
        bool fx=page_==View::Filter||page_==View::Resonator||page_==View::Amp||page_==View::Fx||page_==View::Lfo1||page_==View::Lfo2||mixer;
        int encoded=master?(page_==View::Delay?16:page_==View::Reverb?24:page_==View::Compressor?8:0)+control:mixer?48:page_==View::Fx?24+track_fx_controls[control]:page_==View::Lfo1?32+control:page_==View::Lfo2?40+control:page_==View::Amp?amp_controls[control]+16:page_==View::Filter?filter_controls[control]:fx?resonator_controls[control]+8:control;
        if(page_==View::Master&&control>=4)return true;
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
        ControlView v{};v.mute_mode=mute_mode_;v.recording=recording_;v.selected=selected_;v.view=selected_;v.edit_step=-1;v.page=int(page_);v.changed=now<changed_until_?changed_:255;v.window=has_window(session)?int(window_):0;
        {auto d=seq_.display(now*1000);v.seq_mode=d.mode;v.seq_sel=d.sel;v.seq_live=d.live;v.seq_pick=d.pick;v.seq_folder=d.pick_folder;v.seq_item=d.pick_item;v.seq_column=d.pick_column;
         v.seq_value0=d.values[0];v.seq_value1=d.values[1];v.seq_value2=d.values[2];v.seq_value3=d.values[3];v.toast=d.toast;v.toast_age=d.toast_age;}
        if(has_window(session)&&window_==Window::Mute)v.pending=int(pending_[session]);
        auto age10=[now](double t){double a=(now-t)*100;return a<0||a>=255?255:int(a);};
        if(page_==View::Boot&&now-boot_start_>=boot_seconds)v.page=int(boot_return_);
        v.boot_ms=int(std::clamp((now-boot_start_)*1000,0.0,65535.0));
        v.folder=picker_style_|(pick_sort_<<1);v.cursor=pick_cursor_;v.family=pick_prev_;v.column=age10(pick_moved_);v.pick_flash=age10(pick_flash_);
        v.set_screen=set_screen_;v.set_cursor=set_cursor_;v.set_first=set_first_;v.set_confirm=set_confirm_;v.set_ok=set_ok_;v.set_picker=picker_style_;v.set_boot=boot_anim_;
        v.set_display=look_display_;v.set_saver=look_saver_;v.set_leds=look_leds_;v.set_colours=look_colours_;
        v.slide_dir=slide_dir_;v.slide_age=age10(slide_time_);v.slide_screen=slide_screen_;v.slide_cursor=slide_cursor_;v.slide_first=slide_first_;
        for(int i=0;i<ui::name_length;++i)v.name[i]=name_[i];
        v.name_spin=name_spin_;v.name_spin_age=age10(name_spin_time_);v.name_scramble_age=age10(name_scramble_time_);
        {double age=(now-ui_toast_time_)*1000;if(ui_toast_&&age>=0&&age<65535&&(!v.toast||age<v.toast_age)){v.toast=ui_toast_;v.toast_age=int(age);}}
        if(has_window(session)&&(window_==Window::Accent||window_==Window::Slide)){
            const auto& st=instrument_.look();bool accent=window_==Window::Accent;const auto& a=accent?st.accent:st.slide;
            int track=win_scope_?win_track_:selected_;
            v.win_scope=win_scope_;v.win_track=win_track_;v.win_cursor=win_cursor_;v.win_level=st.accent_amount;
            v.win_steps=win_scope_?((a[1]>>win_track_&1)?a[2+win_track_]:a[0]):a[0];v.win_own=a[1];
            v.win_age=int(std::min(65535.0,std::max(0.0,(now-win_flash_)*1000)));
            for(int i=0;i<16;++i){v.win_v[i]=255;if(!accent&&win_scope_){int l=first_lock(st.tracks[track].steps[i]);if(l>=0)v.win_v[i]=l;}}
        }
        if(session<0||session>=16)return v;
        const auto& holds=holds_[session];unsigned order=0;
        if(!has_window(session) && page_!=View::Picker && recording_ && !holds[int(Button::Track)].down)for(int s=0;s<step_count;++s){const auto& h=holds[7+s];if(h.down && !h.selection && h.order>order){order=h.order;v.view=h.track;v.edit_step=s;}}
        return v;
    }
};
using Controller=BasicController<Instrument>;
}
