#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
namespace infinity::gin0928::control {
struct Tables {
    static constexpr int N=4096;
    static constexpr double pi=3.1415926535897932384626433832795;
    std::array<double,N+1> frac{},quarter{};
    Tables() noexcept {
        for(int i=0;i<=N;++i) {
            frac[i]=std::exp2(double(i)/N);
            quarter[i]=std::sin(double(i)/N*(pi*.5));
        }
    }
    float exp2(float x)const noexcept {
        if(!(std::abs(x)<=8.f))return std::exp2(x);
        int adj=int(x);
        if(float(adj)>x)--adj;
        const double at=(double(x)-adj)*N;
        const int i=std::min(int(at),N-1);
        const double y=frac[i]+(frac[i+1]-frac[i])*(at-i);
        const uint64_t bits=uint64_t(1023+adj)<<52;
        double scale;
        std::memcpy(&scale,&bits,sizeof(scale));
        return float(y*scale);
    }
    double sine(double x)const noexcept {
        if(!(std::abs(x)<=4*pi))return std::sin(x);
        const auto wrap=[&](double a){if(a>pi)a-=2*pi;else if(a<-pi)a+=2*pi;return a;};
        x=wrap(wrap(x));
        double a=std::abs(x);
        if(a>pi*.5)a=pi-a;
        const double at=a*(2*N/pi);const int i=std::min(int(at),N-1);
        const double y=quarter[i]+(quarter[i+1]-quarter[i])*(at-i);
        return std::copysign(y,x);
    }
};
}
