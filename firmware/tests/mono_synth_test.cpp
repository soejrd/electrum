// SPDX-License-Identifier: GPL-3.0-only
#include "core/mono_synth.h"
#include <cassert>
#include <vector>
#include <cstring>
#include <cmath>
extern "C" {
unsigned m2k_synth_size();void m2k_synth_reset(void*);void m2k_synth_controls(void*,const uint8_t*);void m2k_synth_external(void*,int);void m2k_synth_trig(void*,int);void m2k_synth_block(void*,int,int,int16_t*);
#ifdef MD_UPSTREAM_REFERENCE
void reference_synth(short*,int,int,const unsigned char*,int);
#endif
}
int main(){for(int model:{0,1,14,2,3,4,9,5,10,6,7,8})for(int control:{0,64,127}){
 md::Controls controls;controls.fill(control);md::Hit hit;hit.trigger.note=48;
 md::MonoSynth a(model),b(model),other(model);a.external_note(60);b.external_note(60);
 a.note_on(hit,controls);b.note_on(hit,controls);
 std::vector<float>x(4096),y(4096);a.render(x.data(),x.size());
 for(int i=0;i<4096;){int n=std::min(37,4096-i);b.render(y.data()+i,n);float discard[16];other.render(discard,16);i+=n;}
 assert(x==y);for(float v:x)assert(std::isfinite(v));
 a.note_off();a.render(x.data(),1024);assert(x[1023]==0);
#ifdef MD_UPSTREAM_REFERENCE
 std::vector<std::max_align_t> state((m2k_synth_size()+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
 m2k_synth_reset(state.data());m2k_synth_external(state.data(),60);m2k_synth_controls(state.data(),controls.data());m2k_synth_trig(state.data(),model);
 int16_t extracted[4096],reference[4096];for(int p=0;p<4096;p+=16)m2k_synth_block(state.data(),model,48,extracted+p);
 reference_synth(reference,4096,model,controls.data(),48);assert(!std::memcmp(extracted,reference,sizeof extracted));
#endif
}}
