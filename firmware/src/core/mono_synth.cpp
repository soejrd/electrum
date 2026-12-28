// SPDX-License-Identifier: GPL-3.0-only
#include "mono_synth.h"
#include <algorithm>
#include <cstdlib>
extern "C" {
unsigned m2k_synth_size();void m2k_synth_reset(void*);void m2k_synth_controls(void*,const uint8_t*);void m2k_synth_fine(void*,const uint8_t*);void m2k_synth_trig(void*,int);void m2k_synth_block(void*,int,int,int16_t*);void m2k_synth_external(void*,int);
}
namespace md {
MonoSynth::MonoSynth(int model):model_(model){if(m2k_synth_size()>context_bytes)std::abort();reset();}
void MonoSynth::reset(){m2k_synth_reset(memory_);effective_.fill(64);set_base(effective_);pos_=16;gate_=false;level_=0;note_=60;velocity_=1;}
void MonoSynth::external_note(int note){m2k_synth_external(memory_,note);}
void MonoSynth::set_base(const Controls& v){effective_=v;m2k_synth_controls(memory_,v.data());}
void MonoSynth::set_fine(const Controls& hundredths){m2k_synth_fine(memory_,hundredths.data());}
void MonoSynth::note_on(const Hit& h,const Controls& base){effective_=base;for(int c=0;c<8;c++)if(h.lock_mask&(1<<c))effective_[c]=h.locks[c];m2k_synth_controls(memory_,effective_.data());m2k_synth_trig(memory_,model_);note_=h.trigger.note;velocity_=h.trigger.velocity/127.f;gate_=true;pos_=16;}
void MonoSynth::render(float* out,uint32_t frames){for(unsigned i=0;i<frames;i++){if(pos_==16){m2k_synth_block(memory_,model_,note_,block_);pos_=0;}level_=gate_?std::min(1.f,level_+1.f/128):std::max(0.f,level_-1.f/441);out[i]=block_[pos_++]/32768.f*level_*velocity_;}}
}
