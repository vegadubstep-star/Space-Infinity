#include "CircuitVoicingPair.h"
#include <array>
#include <random>
#include <chrono>
#include <iostream>
#include <iomanip>
template<bool Pair> double bench(bool moving){
    std::array<infinity::CircuitVoicing,24> states{};for(auto& c:states)c.prepare(192000);
    volatile float sink=0;
    float x=.1f,y=-.2f,signature=.65f,density=.25f;
    const auto start=std::chrono::steady_clock::now();
    for(unsigned n=0;n<200000;++n){
        x+=n%200<100?.004f:-.004f;y+=n%160<80?.005f:-.005f;
        if(moving){signature=float(n%657)/656;density=float(n%943)/942;}
        for(auto& c:states){float l,r;
            if constexpr(Pair){auto a=infinity::circuitVoicingPair(c,x,y,signature,density);l=a[0];r=a[1];}
            else{l=c.process(x,0,signature,density);r=c.process(y,1,signature,density);}
            sink+=l+r;
        }
    }
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(int argc,char**){
    std::mt19937 rng(254444);std::uniform_real_distribution<float> u(-1,1);
    infinity::CircuitVoicing a,b;
    for(int n=0;n<2000000;++n){
        if(n%8191==0){double sr=std::array<double,3>{176400.,192000.,384000.}[n%3];a.prepare(sr);b.prepare(sr);}
        const float l=u(rng),r=u(rng),signature=.5f+.5f*u(rng),density=.5f+.5f*u(rng);
        const float x=a.process(l,0,signature,density),y=a.process(r,1,signature,density);
        const auto z=infinity::circuitVoicingPair(b,l,r,signature,density);
        if(x!=z[0]||y!=z[1]||a.bass!=b.bass||a.mud!=b.mud||a.air!=b.air||a.dcIn!=b.dcIn||a.dcOut!=b.dcOut){std::cerr<<"Pair mismatch "<<n<<"\n";return 1;}
    }
    std::cout<<"2M exact result and independent double state checks\n";
    if(argc>1)for(bool moving:{false,true})for(int t=0;t<5;++t){
        double a,b;if(t%2){b=bench<true>(moving);a=bench<false>(moving);}else{a=bench<false>(moving);b=bench<true>(moving);}
        std::cout<<moving<<','<<t<<','<<a<<','<<b<<','<<100*(1-b/a)<<"\n";
    }
}
