#pragma once
// Separate bounded numerical research policy. No sample or state update is
// omitted. Original exact arithmetic remains the default. Table is owned by
// the source Bank, explicitly constructed at prepareToPlay, never on audio.
#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <cstdint>
namespace infinity::gin0928::math {
inline constexpr int tanhSize=16384;
struct TanhTable {
    std::array<float,tanhSize+1> values;
    TanhTable(){for(int i=0;i<=tanhSize;++i)values[i]=float(std::tanh(double(i)/4096.));}
    float read(float x)const noexcept {
        if(!(std::abs(x)<=4.f))return std::tanh(x);
        const float at=std::abs(x)*4096.f;
        const auto i=std::min(int(at),tanhSize-1);
        const float f=at-float(i);
        return std::copysign(values[i]+(values[i+1]-values[i])*f,x);
    }
};
inline double sine(double x)noexcept {
    constexpr double p=3.1415926535897932384626433832795;
    if(!(std::abs(x)<=4*p))return std::sin(x);
    if(x>p)x-=2*p;else if(x<-p)x+=2*p;
    if(x>p)x-=2*p;else if(x<-p)x+=2*p;
    if(x>p*.5)x=p-x;else if(x<-p*.5)x=-p-x;
    const double z=x*x;
    double c=-1./1307674368000.;
    c=c*z+1./6227020800.;c=c*z-1./39916800.;c=c*z+1./362880.;
    c=c*z-1./5040.;c=c*z+1./120.;c=c*z-1./6.;
    return x+(x*z)*c;
}
inline float exp2(float x)noexcept {
    if(!(std::abs(x)<=8.f))return std::exp2(x);
    const int n=int(x>=0?double(x)+.5:double(x)-.5);
    const double r=(double(x)-n)*.693147180559945309417232121458;
    double c=1./362880.;
    c=c*r+1./40320.;c=c*r+1./5040.;c=c*r+1./720.;
    c=c*r+1./120.;c=c*r+1./24.;c=c*r+1./6.;c=c*r+.5;c=c*r+1.;c=c*r+1.;
    // Project's actual processor target is C++17; memcpy is exact portable
    // object-representation transfer (not aliasing or a C++20 bit_cast).
    const uint64_t bits=uint64_t(1023+n)<<52;
    double scale;
    static_assert(sizeof(scale)==sizeof(bits),"binary64 scale storage");
    std::memcpy(&scale,&bits,sizeof(scale));
    return float(c*scale);
}
}

