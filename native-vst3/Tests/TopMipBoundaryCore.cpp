#include "BuiltinFrameRead.h"
#include "ManualUnison.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>
int main(int argc,char**){
    std::mt19937_64 rng(20261222);std::uniform_real_distribution<double> u(0,1);
    infinity::UnisonRateRamp ramp;infinity::UnisonRateRamp::Rates targets{};
    std::vector<float> bank(17*9*512);for(auto& f:bank)f=float(2*u(rng)-1);
    int selected=0;
    for(int sweep=0;sweep<2500;++sweep){
        const int count=1+int(rng()%128);
        const int topo=count;
        for(int i=0;i<count;++i)targets[i]=std::exp2(6*u(rng)-3);
        ramp.prepare(targets,count,topo,1+int(rng()%200));
        for(int step=0;step<240;++step){
            ramp.advance(count);
            const auto limit=ramp.topMipRateLimit();
            // Random below/above limit and very close boundary, e.g. one ULP.
            const double rate=limit*(step%3==0?std::nextafter(1.,0.):.2+1.6*u(rng));
            if(rate<limit){
                ++selected;
                for(int i=0;i<count;++i){
                    const float l=std::clamp(float(std::log2(std::max(1.e-30,rate*1024))+ramp.logarithms[i]),0.f,8.f);
                    if(l!=0){std::cerr<<"false zero-mip selection "<<l<<"\n";return 1;}
                }
            }
            auto frame=infinity::BuiltinFrameRead::prepare(bank.data(),0,float(u(rng)));
            const double ph=u(rng);
            if(frame.sampleWrapped(ph,0)!=frame.sampleMip0Wrapped(ph)){
                std::cerr<<"top mip interpolation mismatch\n";return 2;
            }
        }
    }
    // Rapid retarget with same topology, mid-ramp as well as completed ramp.
    for(int n=0;n<80000;++n){
        if(n%31==0){for(int i=0;i<16;++i)targets[i]=std::exp2(2*u(rng)-1);ramp.prepare(targets,16,16,360);}
        ramp.advance(16);const auto rate=std::nextafter(ramp.topMipRateLimit(),0.);
        for(int i=0;i<16;++i)if(std::clamp(float(std::log2(rate*1024)+ramp.logarithms[i]),0.f,8.f)!=0)return 3;
    }
    std::cout<<"600,000 frame parity and "<<selected<<" conservative bound selections; 80,000 rapid-retarget samples passed\n";
    if(argc>1){
        constexpr int loops=1000000;
        const auto frame=infinity::BuiltinFrameRead::prepare(bank.data(),0,0.f);
        for(int note=0;note<4;++note){
            const double rate=.00015*(note+1);
            std::array<double,16> increments{},phase{},logs{};
            for(int i=0;i<16;++i){increments[i]=rate*std::exp2(.1*(u(rng)-.5));logs[i]=std::log2(increments[i]/rate);phase[i]=u(rng);}
            volatile float sink=0;
            auto run=[&](bool fast){auto p=phase;double r=rate;float sum=0;auto t=std::chrono::steady_clock::now();
                for(int n=0;n<loops;++n){r=rate+1e-10*(n%7);const auto base=fast?0.:std::log2(r*1024);
                    for(int i=0;i<16;++i){double q=p[i]+increments[i]+(r-rate);if(q>=1)q-=1;p[i]=q;
                        sum+=fast?frame.sampleMip0Wrapped(q):frame.sampleWrapped(q,std::clamp(float(base+logs[i]),0.f,8.f));}}
                sink=sum;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/loops;};
            for(int rep=0;rep<3;++rep){double a,b;if(rep%2){b=run(true);a=run(false);}else{a=run(false);b=run(true);}std::cout<<rate<<","<<rep<<","<<a<<","<<b<<","<<100*(1-b/a)<<"\n";}
        }
    }
}
