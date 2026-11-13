// SPDX-License-Identifier: GPL-3.0-only
#include "mono_synth.h"
#include <algorithm>
extern "C" {
unsigned m2k_synth_size();void m2k_synth_reset(void*);void m2k_synth_controls(void*,const uint8_t*);void m2k_synth_trig(void*,int);void m2k_synth_block(void*,int,int,int16_t*);void m2k_synth_external(void*,int);
}
namespace md {
MonoSynth::MonoSynth(int model):memory_((m2k_synth_size()+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t)),model_(model){reset();}
void MonoSynth::reset(){m2k_synth_reset(memory_.data());effective_.fill(64);set_base(effective_);pos_=16;gate_=false;level_=0;note_=60;velocity_=1;}
void MonoSynth::external_note(int note){m2k_synth_external(memory_.data(),note);}
void MonoSynth::set_base(const Controls& v){effective_=v;m2k_synth_controls(memory_.data(),v.data());}
void MonoSynth::note_on(const Hit& h,const Controls& base){effective_=base;for(int c=0;c<8;c++)if(h.lock_mask&(1<<c))effective_[c]=h.locks[c];m2k_synth_controls(memory_.data(),effective_.data());m2k_synth_trig(memory_.data(),model_);note_=h.trigger.note;velocity_=h.trigger.velocity/127.f;gate_=true;pos_=16;}
void MonoSynth::render(float* out,uint32_t frames){for(unsigned i=0;i<frames;i++){if(pos_==16){m2k_synth_block(memory_.data(),model_,note_,block_);pos_=0;}level_=gate_?std::min(1.f,level_+1.f/128):std::max(0.f,level_-1.f/441);out[i]=block_[pos_++]/32768.f*level_*velocity_;}}
}
