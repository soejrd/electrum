// SPDX-License-Identifier: MIT
// The drive the instrument has (TrackInsert, taken from mix_fx.h by build.sh) and the new one (core/drive.h) over one loop.
#include "core/drive.h"
namespace md {
struct FxValues { int v[8];int operator[](int i)const{return v[i];} };
#include "insert.inc"
}
float std::exp(float x){return md::fast::exp(x);}
float std::exp2(float x){return md::fast::exp2(x);}
float std::pow(float a,float b){return md::fast::pow(a,b);}
extern "C" void* memcpy(void* to,const void* from,__SIZE_TYPE__ n){for(__SIZE_TYPE__ i=0;i<n;++i)static_cast<char*>(to)[i]=static_cast<const char*>(from)[i];return to;}
static constexpr unsigned most=200000;
static float dry[most],fade[most],wet[2][most];
template<class D> static void loop(D& d,float* out,unsigned n){       // twice, so that the loop joins up
    for(int pass=0;pass<2;++pass){for(unsigned i=0;i<n;++i)out[i]=dry[i];for(unsigned i=0;i<n;i+=64)d.process(out+i,n-i<64?n-i:64);}
    for(unsigned i=0;i<n;++i)out[i]*=fade[i];                       // the AMP page comes after the drive
}
extern "C" {
float* lab_dry(){return dry;}
float* lab_fade(){return fade;}
float* lab_out(int which){return wet[which];}
void lab_render(unsigned n,int type,int drive,int bias,int tone){
    if(n>most)n=most;
    md::TrackInsert now;now.reset();now.controls({{0,drive,bias,0,0,tone,type,0}});loop(now,wet[0],n);
    md::Drive fresh;fresh.controls(drive,bias,tone,type);fresh.reset();loop(fresh,wet[1],n);
}
}
extern "C" float fmaxf(float a,float b){return a>b?a:b;}
extern "C" float fminf(float a,float b){return a<b?a:b;}
