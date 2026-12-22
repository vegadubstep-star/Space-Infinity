#include "UnisonSawAvx2.h"
#include "UnisonPulseContiguous.h"
#include <iostream>
#if defined(__x86_64__) || defined(_M_X64)
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <random>
struct Stack {
    double phase{};
    std::array<double,127> extras{};
    std::array<double,128> rates{},spread{};
    std::array<float,128> weights{},stereo{};
};
struct Sample {float raw,side;};
struct Contiguous {alignas(32) std::array<double,128> phases{};std::array<double,128> rates{},spread{};std::array<float,128> weights{},stereo{};};
Contiguous makeContiguous(const Stack& s){Contiguous c;c.phases[0]=s.phase;std::copy(s.extras.begin(),s.extras.end(),c.phases.begin()+1);c.rates=s.rates;c.spread=s.spread;c.weights=s.weights;c.stereo=s.stereo;return c;}
float correction(double phase,double step) noexcept {
    const float t=phase>=1.0?0.f:float(phase),dt=std::clamp(float(std::abs(step)),.0000001f,.49f);
    if(t<dt){const float x=t/dt;return x+x-x*x-1.f;}
    if(t>1.f-dt){const float x=(t-1.f)/dt;return x*x+x+x+1.f;}
    return 0.f;
}
Sample baseline(Stack& s,int total,double rate,double off,float edge,float level,float width,bool clean,Sample out){
    infinity::renderPulseAvx2(s.phase,s.extras.data(),s.rates.data(),s.spread.data(),s.weights.data(),s.stereo.data(),total,rate,off,edge,level,width,clean,out.raw,out.side);
    return out;
}
Sample contiguous(Contiguous& s,int total,double rate,double off,float edge,float level,float width,bool clean,Sample out){
    infinity::renderPulseContiguous(s.phases.data(),s.rates.data(),s.spread.data(),s.weights.data(),s.stereo.data(),
        total,rate,off,edge,level,width,clean,out.raw,out.side);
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
        auto contiguousY=makeContiguous(y);auto yOut=contiguous(contiguousY,total,pitch,0.,1.f,.12f,.9f,true,{.01f,-.02f});
        if(x.phase!=contiguousY.phases[0]||!std::equal(x.extras.begin(),x.extras.end(),contiguousY.phases.begin()+1)||xOut.raw!=yOut.raw||xOut.side!=yOut.side){
            std::cerr<<"AVX2 edge mismatch "<<n<<"\n";return 1;
        }
    }

    auto c=makeContiguous(a);
    for(int n=0;n<1000000;++n){
        int total=8*(1+int(gen()%16));
        double rate=n%1000==0?3.8:n%1001==0?-.7:.0001+.12*u(gen);
        double off=n%7==0?0:.002*(u(gen)-.5);
        float edge=n%3==0?0:n%3==1?.37f:1.f,level=float(u(gen)),width=n%11==0?0:.9f;
        Sample previous{float(2*u(gen)-1),float(2*u(gen)-1)};
        const bool clean=n%7!=0;
        auto x=baseline(a,total,rate,off,edge,level,width,clean,previous);
        auto z=contiguous(c,total,rate,off,edge,level,width,clean,previous);
        if(c.phases[0]!=a.phase||!std::equal(a.extras.begin(),a.extras.end(),c.phases.begin()+1)||z.raw!=x.raw||z.side!=x.side){std::cerr<<"contiguous mismatch "<<n<<"\n";return 1;}

    }
    std::cout<<"AVX2: 1,000,000 exact contiguous ordered mixes and phases (multiples of eight + explicit edge cases)\n";
    if(argc>1){
        for(int kind=0;kind<2;++kind)for(int count:{16,32})for(double rate:{.0007,.003,.025,.11})for(int run=0;run<3;++run){
            const int loops=500000;
            volatile float sink=0;
            auto timing=[&](auto f){auto s=initial;for(int j=0;j<count;++j)s.weights[j]=kind==3?(j%3?0.f:.5f):.5f+.002f*j;float sum=0;auto t=std::chrono::steady_clock::now();
                for(int i=0;i<loops;++i){auto v=f(s,count,rate+1e-8*(i%5),kind==1?double(i%100)*.00001:0.,1.f,.1f,kind==2?0.f:.9f,true,{.012f,-.015f});sum+=v.raw+v.side;}
                sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
            auto timingCont=[&]{auto s=makeContiguous(initial);for(int j=0;j<count;++j)s.weights[j]=.5f+.002f*j;float sum=0;auto t=std::chrono::steady_clock::now();
              for(int i=0;i<loops;++i){auto v=contiguous(s,count,rate+1e-8*(i%5),kind==1?double(i%100)*.00001:0.,1.f,.1f,.9f,true,{.012f,-.015f});sum+=v.raw+v.side;}
              sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
            double x,z;if(run%2){z=timingCont();x=timing(baseline);}else{x=timing(baseline);z=timingCont();}
            std::cout<<kind<<","<<count<<","<<rate<<","<<run<<","<<x<<","<<z<<","<<100*(1-z/x)<<"\n";
        }
    }
#else
    if(infinity::sawAvx2Available())return 1;
    std::cout<<"Non-x64: native fallback selected\n";
#endif
    return 0;
}
