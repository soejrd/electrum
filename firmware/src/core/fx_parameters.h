// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace md {
using FxValues=std::array<int,8>;
// The same values as the effects take them, with their hundredths.
using FxSound=std::array<float,8>;
inline FxSound exact(const FxValues& v){FxSound x{};for(int i=0;i<8;++i)x[std::size_t(i)]=float(v[std::size_t(i)]);return x;}
// Equality by bits, without a floating-point compare for each: this runs every 16 samples.
inline bool same(const FxSound& a,const FxSound& b){
    std::uint32_t x[8],y[8],d=0;std::memcpy(x,a.data(),sizeof x);std::memcpy(y,b.data(),sizeof y);
    for(int i=0;i<8;++i)d|=x[i]^y[i];
    return d==0;
}
// A table with one entry for each whole value, and a line between them.
template<class T,std::size_t n> float between(const T (&table)[n],float at){
    const int i=int(at);const float part=at-float(i),here=float(table[i]);
    return part>0&&i+1<int(n)?here+(float(table[i+1])-here)*part:here;
}
inline constexpr FxValues filter_defaults{{0,127,0,0,0,32,64,0}};
// Physical A-H order; DSP/storage arrays retain stable parameter indices.
inline constexpr std::array<int,8> filter_controls{{4,5,3,7,0,1,2,6}};
inline constexpr std::array<int,8> resonator_controls{{1,3,7,2,0,4,5,6}};
// Small discrete ranges get deliberate movement; continuous controls stay 1:1.
inline int encoder_divisor(int minimum,int maximum){return maximum>minimum&&maximum-minimum<8?8:1;}
struct EncoderDivider {
    int remainder=0;
    int step(int direction,int divisor){
        if((remainder<0&&direction>0)||(remainder>0&&direction<0))remainder=0;
        remainder+=direction;
        if(remainder>=divisor){remainder=0;return 1;}
        if(remainder<=-divisor){remainder=0;return -1;}
        return 0;
    }
};
inline constexpr FxValues resonator_defaults{{0,48,72,64,100,0,64,64}};
// Resonator slot 7 is EXCITE: 0 no new input, 64 unity, 127 ~4x input.
inline constexpr std::array<int,8> amp_controls{{0,1,3,2,4,5,6,7}};
inline constexpr FxValues amp_defaults{{0,100,0,64,0,0,64,127}};
inline constexpr int track_page_count=7;
// Stable storage: SRR, drive, BIAS, delay send, reverb send, TONE, drive type, BITS.
// Types: OVER RAT FUZZ FOLD. BIAS/TONE 64 = neutral, BITS 0 = off.
inline constexpr FxValues track_fx_defaults{{0,0,64,0,0,64,0,0}};
// Physical A-H: DRIVE BIAS TONE TYPE / DEL REV SRR BITS.
inline constexpr std::array<int,8> track_fx_controls{{1,2,5,6,3,4,0,7}};
// SPD, MULT (12 BPM factors, then 12 fixed-120 factors), FADE, DEST,
// WAVE (TRI/SINE/SQR/SAW/EXPO/RAMP/RAND), SPH/SLEW, MODE, DEP.
inline constexpr FxValues lfo_defaults{{80,4,64,0,0,0,0,64}};
inline constexpr FxValues level_defaults{{100,0,0,0,0,0,0,0}};
inline constexpr FxValues master_defaults{{100,0,0,0,0,0,0,0}};
// Threshold, attack, release, makeup, ratio, sidechain (mix or track), SC filter, mix.
inline constexpr FxValues compressor_defaults{{127,16,64,0,1,0,64,0}};
inline constexpr std::array<FxValues,track_page_count> track_defaults{{filter_defaults,resonator_defaults,amp_defaults,track_fx_defaults,lfo_defaults,lfo_defaults,level_defaults}};
inline constexpr int global_page_count=4;
// TIME in 128th notes, ping-pong, bipolar width, feedback, HPF, LPF, REV, VOL.
inline constexpr FxValues delay_defaults{{24,1,127,46,0,127,0,100}};
// PRE, DEC, shelving FREQ/GAIN, HPF, LPF, stereo WIDTH, VOL.
inline constexpr FxValues reverb_defaults{{0,72,100,90,0,127,127,100}};
inline constexpr std::array<FxValues,global_page_count> master_page_defaults{{master_defaults,compressor_defaults,delay_defaults,reverb_defaults}};
inline int master_min(int page,int c){return page==2&&c==0?1:0;}
inline int master_max(int page,int c){return page==0?(c<2?127:0):page==1?(c==4?7:c==5?16:127):page==2?(c==0?128:c==1?1:127):127;}
// Schema 7: 0..8 are explicit tempo tags (1/2..1/512), 9..127 fixed Hz.
inline float amp_frequency(float value,int bpm){return value<9 ? bpm/120.f*float(1u<<int(value)) : .25f*std::pow(12000.f,(value-9)/118.f);}
inline int amp_frequency_step(int old,int bpm,bool up,bool sync){
    float f=amp_frequency(float(old),bpm);
    if(sync){int best=up?8:0;for(int i=0;i<9;++i){float hz=amp_frequency(float(i),bpm);if(up&&hz>f*1.0001f){best=i;break;}if(!up&&hz<f*.9999f)best=i;}return best;}
    // Plain turns only visit fixed-Hz settings, never automatic tempo tags.
    float distance=1e9f;int best=old;
    for(int i=9;i<128;++i){float hz=amp_frequency(float(i),bpm);if(hz<bpm/120.f)continue;float d=up?hz-f:f-hz;if(d>f*.0001f&&d<distance){distance=d;best=i;}}
    return best;
}
inline int migrate_amp_frequency(int old){
    if(old<8)return old+1;
    float hz=.5f*std::pow(32000.f,(old-8)/119.f);
    return std::clamp(9+int(std::lround(118.f*std::log(hz/.25f)/std::log(12000.f))),9,127);
}
// Drive types before pattern schema 14: SOFT SCRM DIST FUZZ FOLD HARD.
inline int migrate_drive_type(int old){constexpr int to[]={0,0,1,2,3,0};return old<0||old>5?old:to[old];}
inline int fx_min(int page,int control){return page==1&&control==1?24:0;}
inline int fx_max(int page,int control){
    if(page==3)return control==6?3:127;
    if(page==4||page==5)return control==1?23:control==3?40:control==4?6:control==6?4:127;
    if(page==6)return control==0?127:0;
    return page==2&&control==2?2:page==1?(control==0?4:control==1?96:127):127;
}
// Which values have hundredths: the ones that glide. Lists, switches, the chords, the delay time in notes and the synced AMP speeds are whole.
inline bool fx_fine(int page,int control){return fx_max(page,control)-fx_min(page,control)>=64&&!(page==1&&control==5);}
inline bool master_fine(int page,int control){return master_max(page,control)-master_min(page,control)>=64&&!(page==2&&control==0);}
}
