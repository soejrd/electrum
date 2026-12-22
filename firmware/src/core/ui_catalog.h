// SPDX-License-Identifier: MIT
// Machine picker order and random names for the panel UI. Same rules as simulator/playground/lib/ui.js (pickerStrip, soundOf,
// engineOf) and lib/system.js (randomName), which the display renderer follows; tests/ui_catalog_test.cpp checks the strip.
#pragma once
#include <array>
#include <cstring>
#include "catalog.h"
namespace md::ui {
constexpr int sort_count=2;
constexpr int tab_counts[sort_count]={7,5};   // SOUND: KICK SNARE TOM HAT CYMBAL PERC SYNTH; ENGINE: TRX EFM PI 808 M2K
inline const char* role_of(int machine){
    const char* name=machine_names[machine];const char* u=std::strchr(name,'_');
    return u?u+1:!std::strncmp(name,"FM+",3)?name+3:name;
}
inline bool family_is(int machine,const char* family){
    const char* name=machine_names[machine];std::size_t n=std::strlen(family);
    if(std::strncmp(name,family,n))return false;
    return name[n]=='_'||(family[n-1]=='+'&&name[n]!=0);
}
inline int family_rank(int machine){
    static const char* const order[]={"TRX","EFM","PI","808","BOHM","FM+","GND","SID","SWAV","DIGI","VOX"};
    for(int i=0;i<11;++i)if(family_is(machine,order[i]))return i;
    return 11;
}
inline bool is_md(int machine){return family_is(machine,"TRX")||family_is(machine,"EFM")||family_is(machine,"PI")||family_is(machine,"808");}
inline int sound_of(int machine){
    if(family_is(machine,"BOHM"))return 0;
    if(!is_md(machine))return 6;
    const char* r=role_of(machine);auto is=[r](const char* s){return !std::strcmp(r,s);};
    if(is("BD")||is("B2")||is("KICK"))return 0;
    if(is("SD"))return 1;
    if(is("XT")||is("MT")||is("XC")||is("LT")||is("HT"))return 2;
    if(is("CH")||is("OH")||is("HH"))return 3;
    if(is("CY")||is("RC")||is("CC"))return 4;
    if(is("CP")||is("RS")||is("CB")||is("MA")||is("CL")||is("ML")||is("LC")||is("MC")||is("HC"))return 5;
    return 6;
}
inline int engine_of(int machine){return family_is(machine,"TRX")?0:family_is(machine,"EFM")?1:family_is(machine,"PI")?2:family_is(machine,"808")?3:4;}
inline int tab_of(int machine,int sort){return sort?engine_of(machine):sound_of(machine);}
// One continuous strip of catalog indices, tab by tab; inside a tab by family, then catalog order (= machine ID order).
struct Strip { std::array<int,machine_count> items{}; int count=0;
    int position(int machine) const {for(int i=0;i<count;++i)if(items[i]==machine)return i;return -1;} };
inline Strip strip(int sort){
    std::array<int,machine_count> order{};
    for(int i=0;i<machine_count;++i){int j=i;while(j>0&&family_rank(order[j-1])>family_rank(i)){order[j]=order[j-1];--j;}order[j]=i;}
    Strip s;
    for(int t=0;t<tab_counts[sort];++t)for(int i:order)if(tab_of(i,sort)==t)s.items[s.count++]=i;
    return s;
}
// Random names (SHIFT+YES in RENAME): two words that fit 12 characters, or syllables with an optional number.
constexpr int name_length=12;
inline void random_name(unsigned& seed,char out[name_length]){
    static const char* const adj[]={"DUSTY","NEON","WARM","COLD","HAZY","DEEP","ACID","IRON","VELVET","BROKEN","GHOST","RUSTY","SOLAR","LUNAR","STATIC","HOLLOW","GLASS","LOOSE","HEAVY","TINY","WILD","SLOW","NIGHT","CHROME"};
    static const char* const noun[]={"KICK","SNARE","TAPE","VOLT","PULSE","GROOVE","CIRCUIT","ENGINE","DRIFT","SIGNAL","MOTOR","TRAIN","ECHO","FIELD","METAL","RITUAL","ORBIT","WAVE","DRUMS","SPARK","FUNK","STEPS","DUST","BLOOM"};
    static const char* const syl[]={"KA","LO","MI","ZU","TRA","VEX","BO","RIN","DA","FLO","GRU","NO","PEL","SKI","TOM","XA","WUB","ZEN","KRO","BLI"};
    auto next=[&seed](unsigned n){seed=seed*1664525u+1013904223u;return (seed>>8)%n;};
    for(;;){
        char buf[32]={};auto add=[&buf](const char* s){std::strncat(buf,s,sizeof buf-std::strlen(buf)-1);};
        if(next(10)<6){add(adj[next(24)]);add(" ");add(noun[next(24)]);}
        else{
            unsigned k=2+(next(10)<4);for(unsigned i=0;i<k;++i)add(syl[next(20)]);
            if(next(100)<35){char num[4]={};unsigned v=1+next(99);if(v>=10){num[0]=char('0'+v/10);num[1]=char('0'+v%10);}else num[0]=char('0'+v);add(" ");add(num);}
        }
        if(std::strlen(buf)>std::size_t(name_length))continue;
        for(int i=0;i<name_length;++i)out[i]=i<int(std::strlen(buf))?buf[i]:' ';
        return;
    }
}
}
