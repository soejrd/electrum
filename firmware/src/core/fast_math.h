// SPDX-License-Identifier: MIT
#pragma once
// Code that a board keeps out of its fastest memory, which is small; the linker script places it.
#ifdef MD_AXI_CODE
#define MD_ROOMY_CODE [[gnu::noinline,gnu::section(".axi_code.core")]]
#else
#define MD_ROOMY_CODE
#endif
// Cheap float approximations for the per-track chain on the Seed (Cortex-M7),
// where newlib's tanhf/expf/sinf/powf cost 100-600 cycles each. Accuracy is
// stated per function and checked by tests/fast_math_test.cpp; none of these
// is bit-identical to libm, so only use them where a ~1e-6 relative error is
// inaudible (control coefficients, shaping curves, LFO and tremolo waves).
#include <cstdint>
#include <cstring>
namespace md::fast {

// On the Cortex-M7 a float compare and its flag transfer cost about 7 cycles,
// against 1.5 for an ordinary operation (measured on the Seed). These compile
// to single min/max/round instructions there. A NaN gives the limit.
inline float min(float a,float b){return __builtin_fminf(a,b);}
inline float max(float a,float b){return __builtin_fmaxf(a,b);}
inline float clamp(float x,float low,float high){return min(max(x,low),high);}
inline float floor(float x){return __builtin_floorf(x);}

// 2^x, relative error < 2e-7 over [-126, 126]; 0 below -126.
inline float exp2(float x){
    // Below -126 the floor is -127, which makes the scale and the result 0.
    x=clamp(x,-127.f,126.f);
    const float whole=floor(x),f=x-whole;   // f in [0,1)
    const int i=int(whole);
    // Relative least-squares fit of 2^f on [0,1), degree 6 (2e-9 before
    // float rounding).
    float p=2.1690609171e-4f;
    p=p*f+1.2443081508e-3f;
    p=p*f+9.6784725545e-3f;
    p=p*f+5.5483524724e-2f;
    p=p*f+2.4022979581e-1f;
    p=p*f+6.9314698706e-1f;
    p=p*f+1.0000000018f;
    const std::uint32_t bits=std::uint32_t(i+127)<<23;
    float scale;std::memcpy(&scale,&bits,4);
    return p*scale;
}
// e^x via exp2.
inline float exp(float x){return exp2(x*1.4426950408889634f);}

// log2(x) for x > 0 (normal floats), absolute error < 3e-7 plus the float
// rounding of the result (< 2e-6 for x in [1e-6, 1e6]).
inline float log2(float x){
    std::uint32_t bits;std::memcpy(&bits,&x,4);
    int e=int((bits>>23)&255u)-127;
    bits=(bits&0x007fffffu)|0x3f800000u;   // mantissa m in [1,2)
    float m;std::memcpy(&m,&bits,4);
    if(m>1.4142135624f){m*=.5f;++e;}      // m in (0.707, 1.414]: |s| <= 0.172
    // log2(m) = 2*atanh((m-1)/(m+1))/ln2, odd series in s.
    const float s=(m-1.f)/(m+1.f),s2=s*s;
    float p=0.1111111111f;           // 1/9
    p=p*s2+0.1428571429f;            // 1/7
    p=p*s2+0.2f;
    p=p*s2+0.3333333333f;
    p=p*s2+1.f;
    return float(e)+2.8853900817779268f*s*p;   // 2/ln2
}
// a^b for a > 0.
inline float pow(float a,float b){return exp2(b*log2(a));}

// sin(2*pi*t) for t in [-0.25, 0.25], absolute error < 1e-6.
inline float sin_quarter(float t){
    const float x=t*6.283185307179586f,x2=x*x;   // |x| <= pi/2
    float p=-2.505210838544172e-8f;   // -1/11!
    p=p*x2+2.755731922398589e-6f;     //  1/9!
    p=p*x2-1.984126984126984e-4f;     // -1/7!
    p=p*x2+8.333333333333333e-3f;     //  1/5!
    p=p*x2-1.666666666666667e-1f;     // -1/3!
    return x+x*x2*p;
}
// sin(2*pi*t) for t in turns (any finite t), absolute error < 1e-6.
inline float sin_turns(float t){
    t-=floor(t);                      // [0,1)
    // Fold to [-0.25,0.25]: sin(2pi t) symmetric about t=0.25 and 0.75.
    if(t>.75f)t-=1.f;
    else if(t>.25f)t=.5f-t;
    return sin_quarter(t);
}
inline float cos_turns(float t){return sin_turns(t+.25f);}
// tan(pi*f) for f in [0, 0.5), relative error < 3e-5 at f = 0.497 (cos(pi*f) is
// small there), < 1e-6 below f = 0.45. Neither angle needs folding.
inline float tan_pi(float f){return sin_quarter(.5f*f)/sin_quarter(.5f-(.5f*f+.25f));}

// tanh(x), absolute error < 3e-7.
inline float tanh(float x){
    const float a=__builtin_fabsf(x);
    if(a<.0625f){const float a2=a*a;const float t=a*(1.f+a2*(-0.3333333333f+a2*(0.1333333333f-a2*0.0539682540f)));return __builtin_copysignf(t,x);}
    const float e=exp2(min(a,12.f)*2.8853900817779268f);   // e^(2a); the result is 1 from 9.02
    return __builtin_copysignf(1.f-2.f/(e+1.f),x);
}
}
