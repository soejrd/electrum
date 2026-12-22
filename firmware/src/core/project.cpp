// SPDX-License-Identifier: MIT
#include "project.h"
#include "catalog.h"
#include "../../g0/common/beats.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace md {
Pattern factory_pattern(int n){
    static constexpr const char* kit[16]={"TRX_BD","TRX_SD","TRX_CP","TRX_CH","TRX_OH","TRX_CB","TRX_CL","TRX_MA","TRX_RS","TRX_CY","TRX_XT","EFM_BD","EFM_SD","EFM_HH","EFM_XT","PI_MT"};
    constexpr int base_velocity=100;
    Pattern p;p.accent_amount=4;
    for(int t=0;t<16;++t){
        auto& track=p.tracks[std::size_t(t)];
        for(int m=0;m<machine_count;++m)if(!std::strcmp(machine_names[m],kit[t]))track.machine=m;
        for(int c=0;c<8;++c)track.source[std::size_t(c)]=machine_defaults[track.machine][c];
        track.trigger[1]=base_velocity;
    }
    const bool beat=n<int(TRX_BEATS);
    char name[33]={};std::snprintf(name,sizeof name,"%s",beat?beats[n].name:"EMPTY");std::copy(name,name+33,p.name.begin());
    if(!beat)return p;
    p.tempo=beats[n].bpm;
    // There is no swing setting yet: the late sixteenths are MICR locks (128 = one step).
    const int late=64+int(std::lround(beats[n].swing*1.28));
    for(int t=0;t<BEAT_EFM_BD;++t)for(int s=0;s<16;++s)if(const int v=beat_hit(unsigned(n),unsigned(t),unsigned(s))){
        auto& step=p.tracks[std::size_t(t)].steps[std::size_t(s)];step.trig=1;
        if(v!=base_velocity)step.trigger_locks[1]=v;
        if((s&1)&&late!=64)step.trigger_locks[6]=late;
    }
    return p;
}
}
