#include "PackedStereoScope.h"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <thread>
#include <iostream>
#include <memory>
#include <random>
int main(int argc,char**){
    using Ring=infinity::PackedStereoScope;
    auto ring=std::make_unique<Ring>();ring->reset();
    if(ring->read(0)!=std::array<float,2>{})return 1;
    std::mt19937 rng(20261222);
    std::uniform_real_distribution<float> dist(-1.f,1.f);
    for(unsigned i=0;i<1000000;++i){const auto l=dist(rng),r=dist(rng);
        ring->write(i,l,r);const auto q=ring->read(i);
        if(q[0]!=l||q[1]!=r||(q[0]+q[1])*.5f!=(l+r)*.5f||
            (q[0]*q[0]+q[1]*q[1])*.5f!=(l*l+r*r)*.5f||
            std::max(std::abs(q[0]),std::abs(q[1]))!=std::max(std::abs(l),std::abs(r)))return 2;
    }
    // Two simultaneous channels are never torn by an overlapping write.
    ring->reset();std::atomic<bool> done{false};
    std::thread writer([&]{for(unsigned i=0;i<1000000;++i){float x=float(i);ring->write(0,x,-x);}done=true;});
    bool valid=true;while(!done){auto q=ring->read(0);if(q[0]!=-q[1])valid=false;}writer.join();
    if(!valid)return 3;
    std::cout<<"1M writes / exact derived values / coherent concurrent stereo passed\n";
    if(argc>1){
        struct Old{std::array<std::atomic<float>,Ring::capacity> l,r,mid,peak,energy;};
        auto old=std::make_unique<Old>();
        std::array<float,512> l{},r{};for(unsigned i=0;i<512;++i){l[i]=dist(rng);r[i]=dist(rng);}
        auto baseline=[&](unsigned n,float a,float b){auto j=n%Ring::capacity;old->l[j].store(a,std::memory_order_relaxed);old->r[j].store(b,std::memory_order_relaxed);old->mid[j].store((a+b)*.5f,std::memory_order_relaxed);old->peak[j].store(std::max(std::abs(a),std::abs(b)),std::memory_order_relaxed);old->energy[j].store((a*a+b*b)*.5f,std::memory_order_relaxed);};
        auto candidate=[&](unsigned n,float a,float b){ring->write(n,a,b);};
        auto measure=[&](auto f){auto t=std::chrono::steady_clock::now();float peakL=0,peakR=0;for(unsigned i=0;i<10000000;++i){float a=l[i%512],b=r[i%512];peakL=std::max(peakL,std::abs(a));peakR=std::max(peakR,std::abs(b));f(i,a,b);}volatile float sink=peakL+peakR;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();};
        for(int rep=0;rep<5;++rep){double a,b;if(rep%2){b=measure(candidate);a=measure(baseline);}else{a=measure(baseline);b=measure(candidate);}std::cout<<a<<","<<b<<","<<100*(1-b/a)<<"%\n";}
    }
}
