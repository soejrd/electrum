// The few library names core/drive.h, fast_math.h and TrackInsert use, for a browser build without a C++ library.
#pragma once
extern "C" void* memcpy(void*,const void*,__SIZE_TYPE__);
namespace std {
using uint32_t=__UINT32_TYPE__;using int32_t=__INT32_TYPE__;using ::memcpy;
inline float abs(float x){return __builtin_fabsf(x);}
inline float sqrt(float x){return __builtin_sqrtf(x);}
inline float copysign(float x,float y){return __builtin_copysignf(x,y);}
inline float floor(float x){return __builtin_floorf(x);}
inline float round(float x){return __builtin_copysignf(__builtin_floorf(__builtin_fabsf(x)+.5f),x);}
template<class T> T max(T a,T b){return a<b?b:a;}
template<class T> T min(T a,T b){return b<a?b:a;}
template<class T> T clamp(T x,T a,T b){return x<a?a:b<x?b:x;}
float exp(float);float exp2(float);float pow(float,float);
}
