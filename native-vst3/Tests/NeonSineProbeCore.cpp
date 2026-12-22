#include "UnisonNeonFast.h"
#include <iostream>
#if defined(__aarch64__) || defined(_M_ARM64)
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
namespace probe {
inline bool sine(double* phases,const double* rates,const double* spread,double rate,
                 double offset,double* increments,float* samples) noexcept{
    float64x2_t wrapped,step;
    if(!infinity::neon::advancePair(phases,rates,spread,rate,offset,wrapped,step))return false;
    constexpr double pi=3.1415926535897932384626433832795;
    const auto angle=vcvt_f64_f32(vcvt_f32_f64(vmulq_n_f64(wrapped,2*pi)));
    const auto reflect=vsubq_f64(vdupq_n_f64(pi),angle),last=vsubq_f64(angle,vdupq_n_f64(2*pi));
    auto x=vbslq_f64(vcgtq_f64(angle,vdupq_n_f64(.5*pi)),reflect,angle);
    x=vbslq_f64(vcgtq_f64(angle,vdupq_n_f64(1.5*pi)),last,x);
    auto z=vmulq_f64(x,x),p=vdupq_n_f64(1./355687428096000.);
    p=vaddq_f64(vdupq_n_f64(-1./1307674368000.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./6227020800.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./39916800.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./362880.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./5040.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(1./120.),vmulq_f64(z,p));
    p=vaddq_f64(vdupq_n_f64(-1./6.),vmulq_f64(z,p));
    auto wave=vcvt_f32_f64(vmulq_f64(x,vaddq_f64(vdupq_n_f64(1.),vmulq_f64(z,p))));
    vst1q_f64(phases,wrapped);vst1q_f64(increments,step);vst1_f32(samples,wave);return true;
}
}
int main(int argc,char**){
    std::mt19937_64 rng(20261222);std::uniform_real_distribution<double> u(0,1);
    uint32_t maxUlp=0;double maxError=0;
    auto ulps=[](float x,float y){if(x==y)return uint32_t(0);uint32_t a,b;std::memcpy(&a,&x,4);std::memcpy(&b,&y,4);return a>b?a-b:b-a;};
    for(unsigned i=0;i<1000000;++i){
        double a[2]{u(rng),u(rng)},b[2]{a[0],a[1]},rates[2]{.8+.4*u(rng),.8+.4*u(rng)},spread[2]{2*u(rng)-1,2*u(rng)-1},ia[2]{},ib[2]{};
        float x[2]{},y[2]{};
        const double rate=i%99==0?3.1:i%97==0?-1.3:.17*u(rng),offset=.01*(u(rng)-.5);
        bool original=infinity::neon::smooth(a,rates,spread,rate,offset,2,ia,x);
        bool candidate=probe::sine(b,rates,spread,rate,offset,ib,y);
        if(original!=candidate||a[0]!=b[0]||a[1]!=b[1]||ia[0]!=ib[0]||ia[1]!=ib[1])return 1;
        if(candidate)for(int j=0;j<2;++j){
            const float precise=float(std::sin(double(float(6.283185307179586476925286766559*b[j]))));
            maxUlp=std::max(maxUlp,ulps(precise,y[j]));maxError=std::max(maxError,std::abs(double(x[j])-y[j]));
        }
    }
    std::cout<<"ARM64 sine hypothesis: 1M pairs, max double-reference ULP "<<maxUlp<<", max legacy error "<<maxError<<"\n";
    if(maxUlp>2||maxError>2.e-7)return 2;
    if(argc>1){
        std::array<double,16> initial{},rates{},spread{};
        for(int i=0;i<16;++i){initial[i]=u(rng);rates[i]=.8+.4*u(rng);spread[i]=2*u(rng)-1;}
        for(double pitch:{.0007,.003,.025,.11})for(int rep=0;rep<3;++rep){
            auto time=[&](bool candidate){
                auto phases=initial;float sum=0;
                const auto begin=std::chrono::steady_clock::now();
                constexpr int loops=1000000;
                for(int k=0;k<loops;++k)for(int j=0;j<16;j+=2){
                    float samples[2];double inc[2];
                    if(candidate)probe::sine(phases.data()+j,rates.data()+j,spread.data()+j,pitch,0.,inc,samples);
                    else infinity::neon::smooth(phases.data()+j,rates.data()+j,spread.data()+j,pitch,0.,2,inc,samples);
                    sum+=samples[0]+samples[1];
                }
                volatile float sink=sum;
                return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-begin).count()/loops;
            };
            double a,b;if(rep%2){b=time(true);a=time(false);}else{a=time(false);b=time(true);}
            std::cout<<pitch<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"%\n";
        }
    }
}
#else
int main(){std::cout<<"ARM64 sine hypothesis: not executed on this architecture\n";}
#endif
