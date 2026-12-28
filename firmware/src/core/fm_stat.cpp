// SPDX-License-Identifier: GPL-3.0-only
// FM+STAT arithmetic adapted from MONO2K 95d5763; see vendor-src/mono2k.
#include "fm_stat.h"
#include "../../vendor-src/mono2k/tables.h"
#include <algorithm>
#include <cstdint>
namespace {
using std::uint32_t;using std::int32_t;using std::uint64_t;using std::int16_t;
static inline int64_t mul_sh(int32_t a,int32_t b,int sh){return (int64_t(a)*b)>>sh;}
static inline uint32_t mulu_hi(uint32_t a,uint32_t b,int sh){return uint32_t((uint64_t(a)*b)>>sh);}
static inline uint64_t mul2_q15(int32_t s,int32_t a,int32_t b){return uint64_t(uint32_t((int64_t(s)*b)>>15))<<32 | uint32_t((int64_t(s)*a)>>15);}
static inline int32_t sinp(uint32_t ph){uint32_t i=ph>>22,f=(ph>>6)&65535;int32_t a=T_SIN[i],b=T_SIN[i+1];return a+(((b-a)*int32_t(f))>>16);}
static uint32_t inc_of(int32_t pq6){pq6=std::clamp<int32_t>(pq6,0,140*64);int32_t oct=pq6/768,r=pq6-oct*768,sh=10-oct;if(sh>=0)return T_INC_TOP[r]>>sh;uint32_t v=T_INC_TOP[r];return v>(0x7fffffffu>>(-sh-1))?0x7fffffffu:v<<-sh;}
template<class T> int32_t P8(const T* t,int i){return std::min(t->eff[i]*256+t->part[i],127*256);}
template<class T> int32_t P7(const T* t,int i){return P8(t,i)>>8;}
template<class T> int32_t PB8(const T* t,int i){return P8(t,i)-64*256;}
static int fr24(int v){return (v*24+8)>>7;}
static uint32_t tq_u32(const uint32_t* t,int32_t q){const uint32_t a=t[q>>8],f=uint32_t(q)&255;if(!f)return a;const uint32_t b=t[(q>>8)+1];return b>=a?a+mulu_hi(b-a,f,8):a-mulu_hi(a-b,f,8);}
static int32_t tq_u16(const uint16_t* t,int32_t q){const int32_t a=t[q>>8],f=q&255;return f?a+(((int32_t(t[(q>>8)+1])-a)*f)>>8):a;}
constexpr int P_SYN=0,M2K_SUB=16;
}
namespace md {
void FmStat::set_base(const Controls& values){base_=values;state_.eff=values;}
void FmStat::set_fine(const Controls& hundredths){for(unsigned c=0;c<8;++c)state_.part[c]=std::uint8_t(hundredths[c]*256/100);}
void FmStat::reset(){state_={};base_.fill(64);state_.eff=base_;pos_=16;gate_=false;level_=0;note_=60;}
void FmStat::note_on(const Hit& hit,const Controls& base){state_.eff=base;for(unsigned c=0;c<8;++c)if(hit.lock_mask&(1<<c))state_.eff[c]=hit.locks[c];state_.ph[0]=1u<<31;state_.ph[1]=state_.ph[2]=0;std::fill_n(state_.ms,6,0);state_.menv[0]=1u<<30;note_=hit.trigger.note;velocity_=hit.trigger.velocity/127.f;gate_=true;pos_=16;}
void FmStat::block(){auto* t=&state_;auto* o=block_;int32_t pitch=note_*64;
#include "../../vendor-src/mono2k/stat_block.inc"
}
void FmStat::render(float* mono,std::uint32_t frames){for(unsigned i=0;i<frames;++i){if(pos_==16){block();pos_=0;}level_=gate_?std::min(1.f,level_+1.f/128):std::max(0.f,level_-1.f/441);mono[i]=(block_[pos_++]/32768.f)*level_*velocity_;}}
}
