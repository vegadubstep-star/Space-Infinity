#include "../Source/UnisonNeonFast.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
#if defined(__aarch64__) || defined(_M_ARM64)
static float blep(double phase,double increment){
    const float t=phase>=1?0.f:float(phase);
    const float dt=std::clamp(float(std::abs(increment)),.0000001f,.49f);
    if(t<dt){const float x=t/dt;return x+x-x*x-1;}
    if(t>1-dt){const float x=(t-1)/dt;return x*x+x+x+1;}
    return 0;
}
int main(){
    std::mt19937_64 rng(26);
    std::uniform_real_distribution<double> u(0,1);
    size_t cases=0;
    float maxError=0;
    for(int i=0;i<100000;++i)for(int shape=0;shape<4;++shape){
        double phases[2]{u(rng),u(rng)},rates[2]{.5+u(rng)*2,.5+u(rng)*2},spread[2]{u(rng)*2-1,u(rng)*2-1};
        const double rate=(i%10==0?1.2:.12)*u(rng)*(i%2?1:-1);
        const double offset=u(rng)*.03;
        const float edge=float(u(rng));
        double expected[2],expectedStep[2];
        bool valid=true;
        for(int j=0;j<2;++j){
            expectedStep[j]=rate*rates[j]*(1.+offset*spread[j]);
            const double next=phases[j]+expectedStep[j];expected[j]=next-std::floor(next);
            valid=valid&&next>=-1&&next<2;
        }
        const double original[2]{phases[0],phases[1]};
        float actual[2]{};double increments[2]{};
        const bool ok=shape==0?infinity::neon::saw(phases,rates,spread,rate,offset,edge,increments,actual):
            shape==1?infinity::neon::pulse(phases,rates,spread,rate,offset,edge,increments,actual):
            infinity::neon::smooth(phases,rates,spread,rate,offset,shape,increments,actual);
        if(ok!=valid)throw std::runtime_error("NEON fallback condition differs");
        if(!ok){if(phases[0]!=original[0]||phases[1]!=original[1])throw std::runtime_error("NEON corrupted fallback phase");continue;}
        for(int j=0;j<2;++j){
            if(std::abs(phases[j]-expected[j])>1.e-14||std::abs(increments[j]-expectedStep[j])>1.e-14)throw std::runtime_error("phase or increment mismatch");
            const double p=expected[j];
            float expectedWave=0;
            if(shape==0)expectedWave=float(2*p-1)-edge*blep(p,expectedStep[j]);
            else if(shape==1){const double q=p-.48;expectedWave=(p<.48?1.f:-1.f)+edge*(blep(p,expectedStep[j])-blep(q-std::floor(q),expectedStep[j]));}
            else if(shape==2)expectedWave=std::sin(float(6.283185307179586476925286766559*p));
            else expectedWave=float(4*std::abs(p-.5)-1);
            maxError=std::max(maxError,std::abs(actual[j]-expectedWave));
            if(std::abs(actual[j]-expectedWave)>4.e-6f)throw std::runtime_error("NEON output exceeds parity tolerance");
            ++cases;
        }
    }
    std::cout<<"NEON "<<cases<<" randomized taps, max error "<<maxError<<", fallback guards: PASS\n";
}
#else
int main(){std::cout<<"NEON not compiled on this architecture; no ARM parity claim\n";}
#endif
