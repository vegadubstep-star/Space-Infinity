#include "UnisonSineAvx2.h"
#include "UnisonSawAvx2.h"
#include <iostream>
#if defined(__x86_64__) || defined(_M_X64)
#include "UnisonSmoothFast.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <random>
#include <cstring>
#include <cstdint>
struct Stack {
    double phase{};
    std::array<double,127> extras{};
    std::array<double,128> rates{},spread{};
    std::array<float,128> weights{},stereo{};
};
struct Sample {float raw,side;};
Sample baseline(Stack& s,int total,double rate,double off,float edge,float level,float width,bool clean,Sample out){
    const auto mix=[&](int i,double inc,float sample){
        const float gain=level*s.weights[i];
        if(gain==0||(clean&&std::abs(inc)>=.5))return;
        out.raw+=sample*gain;
        if(width>0)out.side+=sample*gain*width*s.stereo[i];
    };
    const auto tap=[&](int i,double& p){
        const double inc=rate*s.rates[i]*(off==0?1.:1.+off*s.spread[i]);
        p+=inc;if(p<0||p>=1)p-=std::floor(p);
        mix(i,inc,infinity::plainSmoothWave(p,2));
    };
    tap(0,s.phase);
    int i=1;
    for(;i+1<total;i+=2){
        double increments[2];float waves[2];
        if(infinity::advanceSmoothPair(s.extras.data()+i-1,s.rates.data()+i,s.spread.data()+i,rate,off,2,increments,waves)){
            mix(i,increments[0],waves[0]);mix(i+1,increments[1],waves[1]);
        }else{tap(i,s.extras[i-1]);tap(i+1,s.extras[i]);}
    }
    for(;i<total;++i)tap(i,s.extras[i-1]);
    return out;
}
Sample candidate(Stack& s,int total,double rate,double off,float edge,float level,float width,bool clean,Sample out){
    infinity::renderSineAvx2(s.phase,s.extras.data(),s.rates.data(),s.spread.data(),s.weights.data(),s.stereo.data(),
        total,rate,off,level,width,clean,out.raw,out.side);
    return out;
}
#endif
int main(int argc,char**){
#if defined(__x86_64__) || defined(_M_X64)
    if(!infinity::sawAvx2Available()){std::cout<<"AVX2 unavailable: baseline fallback selected\n";return 0;}
    std::mt19937_64 gen(20261222);
    std::uniform_real_distribution<double> u(0,1);
    Stack a{};
    a.phase=u(gen);
    for(auto& p:a.extras)p=u(gen);
    for(int i=0;i<128;++i){
        a.rates[i]=std::exp2(.25*(u(gen)-.5));a.spread[i]=u(gen)*2-1;
        a.weights[i]=i%17==0?0.f:float(u(gen));a.stereo[i]=float(u(gen)*2-1);
    }
    const Stack initial=a;
    // Explicit boundaries and BLEP widths, including high pitch/large wrap.
    for(int n=0;n<512;++n){
        Stack x=initial,y=initial;
        constexpr double positions[]{0.,1e-13,1e-7,.0001,.49,.5,.9999,.99999999999999};
        for(int i=0;i<127;++i)x.extras[i]=y.extras[i]=positions[(i+n)%8];
        x.phase=y.phase=positions[n%8];
        constexpr double increments[]{0.,1e-13,1e-7,.0001,.4999999999,.5,1.,3.3};
        auto pitch=increments[(n/8)%8];
        auto total=12+n%117; // 12..128, including incomplete final groups
        auto xOut=baseline(x,total,pitch,0.,1.f,.12f,.9f,true,{.01f,-.02f});
        auto yOut=candidate(y,total,pitch,0.,1.f,.12f,.9f,true,{.01f,-.02f});
        if(x.phase!=y.phase||x.extras!=y.extras||std::abs(xOut.raw-yOut.raw)>2.e-6f||std::abs(xOut.side-yOut.side)>2.e-6f){
            std::cerr<<"AVX2 edge mismatch "<<n<<"\n";return 1;
        }
    }

    // Compare the actual vector polynomial one isolated lane at a time.
    unsigned maxUlp=0;double maxTapError=0,maxMixError=0;
    const auto ulps=[](float x,float y){
        if(x==y)return uint32_t(0);
        uint32_t a,b;std::memcpy(&a,&x,4);std::memcpy(&b,&y,4);
        return a>b?a-b:b-a;
    };
    for(int n=0;n<1000000;++n){
        Stack isolated{};
        isolated.phase=u(gen);for(int i=0;i<3;++i)isolated.extras[i]=u(gen);
        isolated.rates.fill(1.);const int lane=n%4;
        isolated.weights[size_t(lane)]=1.f;
        const double phase=lane==0?isolated.phase:isolated.extras[size_t(lane-1)];
        const float angle=float(6.283185307179586476925286766559*phase);
        const float reference=float(std::sin(double(angle)));
        const auto actual=candidate(isolated,4,0.,0.,1.f,1.f,0.f,true,{0,0}).raw;
        maxUlp=std::max(maxUlp,ulps(reference,actual));maxTapError=std::max(maxTapError,std::abs(double(reference)-actual));
    }
    if(maxUlp>2){std::cerr<<"Sine vector lane mismatch "<<maxUlp<<" ULP\n";return 1;}
    Stack b=a;
    for(int n=0;n<1000000;++n){
        int total=n<128?n+1:1+int(gen()%128);
        double rate=n%1000==0?3.8:n%1001==0?-.7:.0001+.12*u(gen);
        double off=n%7==0?0:.002*(u(gen)-.5);
        float edge=n%3==0?0:n%3==1?.37f:1.f,level=float(u(gen)),width=n%11==0?0:.9f;
        Sample previous{float(2*u(gen)-1),float(2*u(gen)-1)};
        const bool clean=n%7!=0;
        auto x=baseline(a,total,rate,off,edge,level,width,clean,previous);
        auto y=candidate(b,total,rate,off,edge,level,width,clean,previous);
        maxMixError=std::max({maxMixError,std::abs(double(x.raw)-y.raw),std::abs(double(x.side)-y.side)});
        if(a.phase!=b.phase||a.extras!=b.extras||std::abs(x.raw-y.raw)>3.e-5f||std::abs(x.side-y.side)>3.e-5f){
            std::cerr<<"AVX2 mismatch at trial "<<n<<" count "<<total<<" main "<<x.raw-y.raw<<" side "<<x.side-y.side<<"\n";return 1;
        }
    }
    std::cout<<"Sine AVX2: 1M isolated actual vector lanes, max double-reference ULP "<<maxUlp<<", absolute "<<maxTapError<<"; 1M bounded ordered mixes / exact phases (1 through 128 taps), max unnormalised mix error "<<maxMixError<<"\n";
    if(argc>1){
        for(int count:{7,8,12,16,32,128})for(double rate:{.0007,.003,.025,.11})for(int run=0;run<3;++run){
            const int loops=1000000;
            volatile float sink=0;
            auto timing=[&](auto f){auto s=initial;float sum=0;auto t=std::chrono::steady_clock::now();
                for(int i=0;i<loops;++i){auto v=f(s,count,rate+1e-8*(i%5),0.,1.f,.1f,.9f,true,{.012f,-.015f});sum+=v.raw+v.side;}
                sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
            double x,y;if(run%2){y=timing(candidate);x=timing(baseline);}else{x=timing(baseline);y=timing(candidate);}
            std::cout<<count<<","<<rate<<","<<run<<","<<x<<","<<y<<","<<100*(1-y/x)<<"\n";
        }
    }
#else
    if(infinity::sawAvx2Available())return 1;
    std::cout<<"Non-x64: native fallback selected\n";
#endif
    return 0;
}
