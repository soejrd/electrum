// SPDX-License-Identifier: MIT
// fast_math.h against libm (double) over dense grids; the bounds are the ones
// stated in the header.
#include "core/fast_math.h"
#include <cassert>
#include <cmath>
#include <algorithm>
#include <cstdio>
template<class F,class G>
static double worst(double a,double b,int n,F fast,G exact,bool relative){
    double w=0;
    for(int i=0;i<=n;++i){double x=a+(b-a)*i/n;double e=exact(x),f=fast(float(x));
        double d=std::abs(f-e);if(relative)d/=std::max(std::abs(e),1e-30);w=std::max(w,d);}
    return w;
}
int main(){
    double e2=worst(-126,126,2000000,[](float x){return md::fast::exp2(x);},[](double x){return std::exp2(double(float(x)));},true);
    double lg=worst(1e-6,1e6,2000000,[](float x){return md::fast::log2(x);},[](double x){return std::log2(double(float(x)));},false);
    double sn=worst(-3,3,2000000,[](float x){return md::fast::sin_turns(x);},[](double x){return std::sin(2*M_PI*double(float(x)));},false);
    double tn=worst(0,.45,500000,[](float x){return md::fast::tan_pi(x);},[](double x){return std::tan(M_PI*double(float(x)));},true);
    double th=worst(-12,12,2000000,[](float x){return md::fast::tanh(x);},[](double x){return std::tanh(double(float(x)));},false);
    std::printf("fast_math worst: exp2 rel %.2e, log2 abs %.2e, sin abs %.2e, tan rel %.2e, tanh abs %.2e\n",e2,lg,sn,tn,th);std::fflush(stdout);
    assert(e2<2e-7&&lg<2e-6&&sn<1e-6&&tn<1e-6&&th<3e-7);
    double tt=worst(.45,.497,100000,[](float x){return md::fast::tan_pi(x);},[](double x){return std::tan(M_PI*double(float(x)));},true);
    std::printf("tan rel near Nyquist %.2e\n",tt);assert(tt<3e-5);
    assert(md::fast::exp2(-200.f)==0.f&&md::fast::tanh(0.f)==0.f&&md::fast::sin_turns(0.f)==0.f);
}
