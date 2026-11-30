// SPDX-License-Identifier: MIT
#pragma once
// SEQ page logic: pattern generators (EUCL, GRID, XFRM, PRST), the preset library and the editing model
// (write on YES, LIVE on double YES, one undo point per gesture, preset pick mode).
// Pure integer logic, no allocation. Port of simulator/display/seqmodel.js; the two must stay in step.
// Steps are velocities 0..127 (0 = no trig). Times are milliseconds supplied by the caller.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
namespace md {
namespace seq {
using Steps=std::array<int,16>;
inline int hits_of(int v){return (v*16+63)/127;}
inline int rot_of(int v){return v*16/128-8;}
inline int mode_index(int v){return v<4?v:std::min(3,v*4/128);}
inline int flip_index(int v){return v*4/128;}
inline int layer_index(int v){return v*3/128;}
inline Steps rotate(const Steps& a,int r){Steps o{};for(int j=0;j<16;++j)o[j]=a[(((j-r)%16)+16)%16];return o;}
inline int rank(int j){static const int bitrev[16]={0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};for(int i=0;i<16;++i)if(bitrev[i]==j)return i;return 0;}
inline int hex_digit(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:0;}
inline Steps hex_steps(const char* s){Steps o{};int n=int(std::strlen(s));for(int j=0;j<16;++j)o[j]=j<n?hex_digit(s[j]):0;return o;}
inline Steps euclid(const std::array<int,4>& p){
    int n=hits_of(p[0]);Steps out{};
    for(int j=0;j<16;++j)if(n&&(j*n)%16<n)out[j]=100;
    return rotate(out,rot_of(p[1]));
}
inline Steps grid_levels(int layer,int x,int y){
    static const char* corners[3][4]={
        {"F0008000F0008000","F0004040F0008020","F0208040F0408000","F2204020F0204028"},
        {"0000F0000000F000","0000F0200000F080","0020F0400400F020","2040F0200420F080"},
        {"A0A0A0A0A0A0A0A0","0A0A0A0A0A0A0A0A","A5A5A5A5A5A5A5A5","8484848484848484"}};
    Steps c00=hex_steps(corners[layer][0]),c10=hex_steps(corners[layer][1]),c01=hex_steps(corners[layer][2]),c11=hex_steps(corners[layer][3]),o{};
    for(int j=0;j<16;++j)o[j]=((c00[j]*(127-x)+c10[j]*x)*(127-y)+(c01[j]*(127-x)+c11[j]*x)*y)/(127*127);
    return o;
}
inline Steps grid(const std::array<int,4>& p){
    Steps lv=grid_levels(layer_index(p[3]),p[0],p[1]),o{};int thr=255-p[2]*2;
    for(int j=0;j<16;++j)o[j]=lv[j]*17>thr?std::clamp(50+lv[j]*5,0,127):0;
    return o;
}
inline Steps transform(const Steps& base,const std::array<int,4>& p){
    Steps out=rotate(base,rot_of(p[0]));int f=flip_index(p[1]);
    if(f==1){Steps t=out;for(int j=0;j<16;++j)out[j]=t[15-j];}
    else if(f==2){for(int& v:out)v=v?0:80;}
    else if(f==3){Steps t=out;for(int j=8;j<16;++j)out[j]=t[15-j];}
    int hit[16],nh=0,empty[16],ne=0;
    for(int j=0;j<16;++j)if(out[j])hit[nh++]=j;
    std::sort(hit,hit+nh,[](int a,int b){return rank(b)<rank(a);});          // finest first
    int thin=(nh*p[2]+63)/127;
    for(int i=0;i<thin;++i)out[hit[i]]=0;
    for(int j=0;j<16;++j)if(!out[j])empty[ne++]=j;                            // after thinning, as in the JS reference
    std::sort(empty,empty+ne,[](int a,int b){return rank(a)<rank(b);});      // downbeats first
    int fill=(ne*p[3]+63)/127;
    for(int i=0;i<fill;++i)out[empty[i]]=64;
    return out;
}
struct Preset{int folder;const char* name;const char* steps;};
inline constexpr int folder_count=5,preset_count=20;
inline const Preset* presets(){
    static const Preset list[preset_count]={
        {0,"4FLR","F000F000F000F000"},{0,"BACK","0000F0000000F000"},{0,"OFFB","00F000F000F000F0"},{0,"8THS","F0A0F0A0F0A0F0A0"},{0,"16TH","F5A5F5A5F5A5F5A5"},{0,"SYNC","F00F00F00F00F000"},
        {1,"4FLR","F000F000F000F000"},{1,"BROKN","F00000A0F0000080"},{1,"HALF","F0000000F0000000"},{1,"SYNC","F00A00F000A00F00"},
        {2,"BACK","0000F0000000F000"},{2,"GHOST","0000F00A0300F0A0"},{2,"ROLL","0000F000000AF0AF"},
        {3,"8THS","8080808080808080"},{3,"OFFB","0080008000800080"},{3,"16TH","A5A5A5A5A5A5A5A5"},{3,"SWING","8050805080508050"},
        {4,"CLAP","0000F0000000F000"},{4,"TOMS","0000000A000A0F00"},{4,"CLAVE","F00A00F000A0F000"}};
    return list;
}
inline int preset_index(int v){return std::min(preset_count-1,v*preset_count/128);}
inline int folder_start(int f){for(int i=0;i<preset_count;++i)if(presets()[i].folder==f)return i;return 0;}
inline int folder_size(int f){int n=0;for(int i=0;i<preset_count;++i)n+=presets()[i].folder==f;return n;}
inline int raw_of_preset(int idx){return (idx*128+preset_count-1)/preset_count;}
inline Steps preset(const std::array<int,4>& p){
    Steps d=hex_steps(presets()[preset_index(p[0])].steps),o{};
    for(int j=0;j<16;++j)o[j]=d[j]?std::clamp((20+d[j]*7)*p[1]/64,1,127):0;
    return o;
}
inline int first_raw(int (*f)(int),int target){for(int v=0;v<128;++v)if(f(v)==target)return v;return target<0?0:127;}
inline int identity_hits(int v){return hits_of(v);}

enum Toast{ToastNone=0,ToastWritten=1,ToastLiveOn=2,ToastLiveOff=3,ToastUndone=4,ToastCleared=5};
struct Display{int mode=0,sel=255,live=0,pick=0,pick_folder=0,pick_item=0,pick_column=0,toast=0,toast_age=0;std::array<int,4> values{};};

class Editor {
    static constexpr double gesture_ms=2000,select_ms=2000,list_ms=1200,toast_ms=1500,double_ms=450;
    static constexpr int defaults[4][4]={{48,64,0,0},{40,40,64,0},{64,0,0,0},{0,64,0,0}};
    struct Param{int slot;char kind;int index;int (*idx)(int);int count;};   // kinds: h hits, b bipolar, n number, x box, p preset
    static const Param* params(int mode,int& n){
        static const Param m0[]={{1,'h',0,nullptr,0},{2,'b',1,nullptr,0}};
        static const Param m1[]={{1,'n',0,nullptr,0},{2,'n',1,nullptr,0},{3,'n',2,nullptr,0},{4,'x',3,layer_index,3}};
        static const Param m2[]={{1,'b',0,nullptr,0},{2,'x',1,flip_index,4},{3,'n',2,nullptr,0},{4,'n',3,nullptr,0}};
        static const Param m3[]={{3,'p',0,nullptr,0},{4,'n',1,nullptr,0}};
        switch(mode){case 0:n=2;return m0;case 1:n=4;return m1;case 2:n=4;return m2;default:n=2;return m3;}
    }
    Steps generate()const{
        switch(mode_){case 0:return euclid(p_[0]);case 1:return grid(p_[1]);case 2:return transform(anchor_,p_[2]);default:return preset(p_[3]);}
    }
    void write(){cur_=generate();}
    void say(int id,double now){toast_=id;toast_at_=now;}
    void touch(int slot,double now){sel_=slot;sel_at_=now;}
    void gesture(int keep,double now){
        if(now-last_edit_>gesture_ms){
            anchor_=cur_;undo_=cur_;have_undo_=true;
            if(mode_==2)for(int i=0;i<4;++i)if(i!=keep)p_[2][i]=defaults[2][i];
        }
        last_edit_=now;
    }
    Steps cur_{},anchor_{},undo_{};std::array<std::array<int,4>,4> p_{};
    int mode_=0,sel_=255;double sel_at_=-1e9,last_edit_=-1e9,list_at_=-1e9,last_yes_=-1e9,toast_at_=-1e9;
    bool live_=false,have_undo_=false,pick_=false;int pick_f_=0,pick_l_=0,pick_c_=1,toast_=0;
    std::array<int,8> acc_{};
public:
    int divider=2;   // detents per change of an enumeration (mode, boxes, presets), so a trackpad does not fly through them
    Editor(){for(int m=0;m<4;++m)for(int i=0;i<4;++i)p_[m][i]=defaults[m][i];for(int j=0;j<16;++j)cur_[j]=j%4==0?110:0;anchor_=cur_;}
    const Steps& steps()const{return cur_;}
    /** Replace the steps the editor starts from (entering the page, another track selected). */
    void load(const Steps& s){cur_=anchor_=s;have_undo_=false;last_edit_=-1e9;}
    void encoder(int slot,int delta,double now){
        int n=0;const Param* list=params(mode_,n);const Param* sp=nullptr;
        for(int i=0;i<n;++i)if(list[i].slot==slot)sp=&list[i];
        bool enumerated=slot==0||(sp&&(sp->kind=='x'||sp->kind=='p'));
        if(enumerated&&divider>1){int& a=acc_[slot]+=delta;if(std::abs(a)<divider){touch(slot,now);return;}delta=a>0?1:-1;acc_[slot]=0;}
        if(slot==0){int m=std::clamp(mode_+delta,0,3);if(m!=mode_){pick_=false;mode_=m;anchor_=cur_;}touch(0,now);return;}
        if(!sp)return;
        int& v=p_[mode_][sp->index];int nv=v;
        switch(sp->kind){
        case 'h':nv=first_raw(identity_hits,std::clamp(hits_of(v)+delta,0,16));break;
        case 'b':nv=std::clamp((std::clamp(rot_of(v)+delta,-8,7)+8)*8,0,127);break;
        case 'x':nv=first_raw(sp->idx,std::clamp(sp->idx(v)+delta,0,sp->count-1));break;
        case 'p':nv=raw_of_preset(std::clamp(preset_index(v)+delta,0,preset_count-1));break;
        default:nv=std::clamp(v+delta*3,0,127);
        }
        v=nv;touch(slot,now);
        if(sp->kind=='p')list_at_=now;
        if(live_){gesture(sp->index,now);write();}
    }
    void push(int slot,double now){
        if(mode_!=3||slot!=3)return;
        int k=preset_index(p_[3][0]),f=presets()[k].folder;pick_=true;pick_f_=f;pick_l_=k-folder_start(f);pick_c_=1;touch(3,now);
    }
    bool arrow(int dir){   // 0 up, 1 down, 2 left, 3 right; false when not in pick mode
        if(!pick_)return false;
        if(dir==2)pick_c_=0;else if(dir==3)pick_c_=1;
        else{int step=dir==0?-1:1;
            if(pick_c_==0){pick_f_=std::clamp(pick_f_+step,0,folder_count-1);pick_l_=0;}
            else pick_l_=std::clamp(pick_l_+step,0,folder_size(pick_f_)-1);}
        return true;
    }
    bool picking()const{return pick_;}
    void yes(double now){
        if(pick_){pick_=false;p_[3][0]=raw_of_preset(folder_start(pick_f_)+pick_l_);if(live_){gesture(0,now);write();}return;}
        bool dbl=now-last_yes_<double_ms;last_yes_=dbl?-1e9:now;
        if(dbl){live_=!live_;say(live_?ToastLiveOn:ToastLiveOff,now);if(!live_)return;}
        anchor_=cur_;undo_=cur_;have_undo_=true;last_edit_=now;write();
        if(!dbl){if(mode_==2)for(int i=0;i<4;++i)p_[2][i]=defaults[2][i];say(ToastWritten,now);}
    }
    void no(double now){
        if(pick_){pick_=false;return;}
        if(have_undo_){cur_=undo_;anchor_=cur_;have_undo_=false;say(ToastUndone,now);}
    }
    Display display(double now)const{
        Display d;d.mode=mode_;d.sel=sel_!=255&&now-sel_at_>select_ms?255:sel_;d.live=live_;
        d.pick=pick_?1:(now-list_at_<list_ms&&mode_==3?2:0);d.pick_folder=pick_?pick_f_:0;d.pick_item=pick_?pick_l_:0;d.pick_column=pick_?pick_c_:0;
        int age=int(now-toast_at_+.5);d.toast=toast_&&age<toast_ms?toast_:0;d.toast_age=d.toast?std::min(65535,age):0;
        for(int i=0;i<4;++i)d.values[i]=p_[mode_][i];
        return d;
    }
};
}
}
