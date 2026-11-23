// SPDX-License-Identifier: GPL-3.0-only
#include "core/fm_stat.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
#ifdef MD_UPSTREAM_REFERENCE
extern "C" void reference_stat(short*,int);
#endif
static std::vector<float> run(unsigned chunk){md::FmStat voice;md::Engine e(voice);md::Hit h;h.trigger.note=48;h.trigger.gate_samples=12000;CHECK(e.enqueue_hit(0,h));std::vector<float> out(16384);for(unsigned p=0;p<out.size();){unsigned n=std::min<unsigned>(chunk,out.size()-p);CHECK(e.render(out.data()+p,n));p+=n;}return out;}
int main(){auto a=run(1),b=run(37),c=run(512);CHECK(a==b&&b==c);double peak=0;for(float x:a){CHECK(std::isfinite(x));peak=std::max(peak,std::abs(double(x)));}CHECK(peak>.01);for(unsigned i=12450;i<a.size();++i)CHECK(a[i]==0);
#ifdef MD_UPSTREAM_REFERENCE
std::vector<short> reference(8192);reference_stat(reference.data(),reference.size());for(unsigned i=128;i<reference.size();++i)CHECK(a[i]==reference[i]/32768.f);std::puts("PASS upstream oscillator sample parity");
#endif
md::FmStat voice;md::Engine silent(voice);md::Hit h;h.trigger.velocity=0;CHECK(silent.enqueue_hit(0,h));std::vector<float> out(1024);CHECK(silent.render(out.data(),out.size()));for(auto x:out)CHECK(x==0);std::puts("PASS FM chunk invariance, finite audio, gate release and zero velocity");}
