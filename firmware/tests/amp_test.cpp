#include "core/amp.h"
#include <cassert>
#include <cmath>
int main(){
 md::Amp a;auto v=md::amp_defaults;v[1]=0;v[2]=1;a.controls(v,120);a.trigger(1000);
 for(int i=0;i<900;++i)assert(std::abs(a.process(1)-1)<1e-6);
 for(int i=0;i<2000;++i)a.process(1);assert(a.process(1)==0);
 a.reset();v[2]=0;a.controls(v,120);a.trigger(1);assert(a.process(1)>.99f);assert(a.process(1)>.9f);
 a.reset();v[2]=2;a.controls(v,120);a.trigger(1000);float energy=0;for(int i=0;i<900;++i)energy+=a.process(1);assert(energy>100);
 for(int i=0;i<1000;++i)a.process(1);assert(a.process(1)==0);
 v[2]=1;v[5]=127;v[4]=100;a.controls(v,120);a.reset();a.trigger(10000);bool negative=false;for(int i=0;i<1000;++i){float y=a.process(1);negative|=y<-.5f;}assert(negative);

 v[6]=0;a.controls(v,120);assert(a.right<1e-6);v[6]=127;a.controls(v,120);assert(std::abs(a.left)<1e-6);
 assert(md::amp_frequency(2,120)==4);assert(md::amp_frequency(2,60)==2);assert(md::amp_frequency(21,120)==md::amp_frequency(21,60));
 for(int bpm:{30,120,300}){
  int code=0;float last=md::amp_frequency(code,bpm);
  for(int i=0;i<128;++i){int next=md::amp_frequency_step(code,bpm,true,false);if(next==code)break;assert(next>=9);float hz=md::amp_frequency(next,bpm);assert(hz>last);last=hz;code=next;}
  assert(code==127);assert(std::abs(last-3000)<.01f);
  for(int i=0;i<9;++i){assert(std::abs(md::amp_frequency(i,bpm)-bpm/120.f*(1<<i))<.001f);}
 }
 assert(md::migrate_amp_frequency(0)==1);assert(md::migrate_amp_frequency(7)==8);
 // Block process() equals per-sample process() across modes, curves, tremolo and triggers.
 unsigned seed=3;auto rnd=[&seed]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
 for(int run=0;run<200;++run){
  auto w=md::amp_defaults;for(int c=0;c<8;++c)if(rnd()%2)w[c]=int(rnd()%128);
  md::Amp p,q;p.controls(w,120);q.controls(w,120);
  for(int block=0;block<60;++block){
   unsigned n=1+rnd()%48;float x[48],y[48];for(unsigned i=0;i<n;++i)x[i]=y[i]=float(int(rnd()%2001)-1000)/1000.f;
   if(rnd()%5==0){unsigned g=rnd()%3000;p.trigger(g);q.trigger(g);}
   for(unsigned i=0;i<n;++i)x[i]=p.process(x[i]);q.process(y,n);
   for(unsigned i=0;i<n;++i)assert(x[i]==y[i]);
  }
 }
 // Incremental controls() equals a full recompute (forced by a tempo change).
 {
  md::Amp p,q;auto w=md::amp_defaults;int bpm=120;p.controls(w,bpm);q.controls(w,bpm);p.trigger(20000);q.trigger(20000);
  for(int step=0;step<3000;++step){
   const unsigned c=rnd()%8;w[c]=int(rnd()%128);if(rnd()%50==0)bpm=60+int(rnd()%120);
   if(rnd()%40==0){unsigned g=rnd()%3000;p.trigger(g);q.trigger(g);}
   p.controls(w,bpm);q.controls(w,bpm+1);q.controls(w,bpm);
   assert(p.left==q.left&&p.right==q.right);
   for(int i=0;i<16;++i){const float x=float(int(rnd()%2001)-1000)/1000.f;assert(p.process(x)==q.process(x));}
  }
 }
}
