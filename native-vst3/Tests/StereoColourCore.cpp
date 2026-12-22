#include "StereoCircuitKernels.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <iomanip>
template<int Mode> double bench(int settings){
    std::array<AnalogueColour,24> v{};volatile float sum=0;
    const auto s=settings==0?AnalogueColourSettings::make(0,0,.1f,.3f,192000):settings==1?AnalogueColourSettings::make(.32f,.1f,.3f,.1f,192000):AnalogueColourSettings::voltage(.3f,.1f,.4f,.25f,192000,1.4f);
    float a=.1f,b=-.1f;auto start=std::chrono::steady_clock::now();
    for(int n=0;n<120000;++n){
        a+=n%200<100?.004f:-.004f;b+=n%160<80?.005f:-.005f;
        for(auto& x:v){std::array<float,2> y;
            if constexpr(Mode==0)y={x.process(a,s,0),x.process(b,s,1)};
            else y=infinity::colourPair(x,s,a,b);
            sum+=y[0]+y[1];
        }
    }
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
int main(int argc,char**){
    std::mt19937 rng(91245);
    AnalogueColour a,b;
    auto unit=[&]{return float(rng()%10001)*.0001f;};
    AnalogueColourSettings s;
    for(int n=0;n<2000000;++n){
        if(n%10000==0)a=b={};
        if(n%29==0){
            const float drive=n%3?unit():0,asym=n%5?unit():0,mem=unit(),coupling=unit();
            s=n%2?AnalogueColourSettings::make(drive,asym,mem,coupling,192000):AnalogueColourSettings::voltage(drive,asym,mem,coupling,192000,1+unit());
        }
        const float l=(unit()*2-1)*.6f,r=(unit()*2-1)*.6f;
        const std::array<float,2> x{a.process(l,s,0),a.process(r,s,1)};
        const auto y=infinity::colourPair(b,s,l,r);
        if(std::memcmp(x.data(),y.data(),sizeof(x))||std::memcmp(&a,&b,sizeof(a))){std::cerr<<"mismatch "<<n<<'\n';return 1;}
    }
    std::cout<<"2M exact pair samples and circuit state (libm)\n";
    if(argc<2)return 0;
    std::cout<<"settings,trial,scalar_ms,pair_ms\n";
    for(int m=0;m<3;++m)for(int trial=0;trial<3;++trial){
        double a,b;
        if(trial%2){b=bench<1>(m);a=bench<0>(m);}
        else{a=bench<0>(m);b=bench<1>(m);}
        std::cout<<m<<','<<trial<<','<<a<<','<<b<<'\n';
    }
}
