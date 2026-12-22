// SPDX-License-Identifier: MIT
// Machine picker strip and random names (src/core/ui_catalog.h). The display renderer orders the strip the same way
// (simulator/display/ui.h picker_strip); simulator/tests/native_picker.py drives both through the emulator.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "core/ui_catalog.h"
using namespace md;
static int find(const char* name){for(int i=0;i<machine_count;++i)if(!std::strcmp(machine_names[i],name))return i;assert(false);return -1;}
int main(){
    for(int sort=0;sort<ui::sort_count;++sort){
        auto s=ui::strip(sort);assert(s.count==machine_count);
        int seen[machine_count]={};int tab=0;
        for(int i=0;i<s.count;++i){++seen[s.items[i]];int t=ui::tab_of(s.items[i],sort);assert(t>=tab&&t<ui::tab_counts[sort]);tab=t;}
        for(int v:seen)assert(v==1);
    }
    auto sound=ui::strip(0);   // SOUND: the KICK tab holds every engine's kick, TRX first, BOHM last
    const char* kicks[]={"TRX_BD","TRX_B2","EFM_BD","PI_BD","808_BD","BOHM_KICK"};
    for(int i=0;i<6;++i)assert(sound.items[i]==find(kicks[i]));
    assert(ui::tab_of(find("FM+STAT"),0)==6&&ui::tab_of(find("PI_RC"),0)==4&&ui::tab_of(find("EFM_HH"),0)==3&&ui::tab_of(find("TRX_CP"),0)==5);
    auto engine=ui::strip(1);  // ENGINE: TRX, EFM, PI, 808, then M2K starting with BOHM
    assert(engine.items[0]==find("TRX_BD")&&ui::tab_of(find("BOHM_KICK"),1)==4);
    assert(engine.items[engine.position(find("PI_HH"))+1]==find("808_BD")&&engine.items[engine.position(find("808_CY"))+1]==find("BOHM_KICK"));
    assert(ui::tab_of(find("808_HT"),0)==2&&ui::tab_of(find("808_LC"),0)==5&&ui::tab_of(find("808_OH"),0)==3);
    assert(engine.items[engine.position(find("BOHM_KICK"))+1]==find("FM+STAT"));
    unsigned seed=1;int distinct=0;char last[ui::name_length]={};
    for(int n=0;n<200;++n){
        char name[ui::name_length];ui::random_name(seed,name);
        assert(name[0]!=' ');
        for(char c:name)assert(c==' '||(c>='A'&&c<='Z')||(c>='0'&&c<='9'));
        if(std::memcmp(name,last,sizeof name))++distinct;std::memcpy(last,name,sizeof name);
    }
    assert(distinct>150);
    std::puts("PASS picker strip order (SOUND / ENGINE) and random names");
}
