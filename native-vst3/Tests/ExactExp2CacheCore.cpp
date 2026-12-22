#include "ExactExp2Cache.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
#include <cstring>
#include <limits>
int main(int argc,char**){
    std::mt19937 rng(123456);
    std::uniform_real_distribution<float> dist(-3.f,3.f);
    infinity::ExactExp2Cache c;float previous=.04f;
    for(unsigned i=0;i<1000000;++i){float value=i%71==0?0.f:i%11==0?dist(rng):previous;
        if(c.get(value)!=(value==0?1.f:std::exp2(value)))return 1;previous=value;}
    if(c.get(0.f)!=1.f||c.get(-0.f)!=1.f||c.get(std::numeric_limits<float>::infinity())!=std::numeric_limits<float>::infinity()||
        c.get(-std::numeric_limits<float>::infinity())!=0.f||!std::isnan(c.get(std::numeric_limits<float>::quiet_NaN())))return 2;
    std::cout<<"1M exact cached exp2 comparisons incl automation, zero, nonfinite\n";
    if(argc>1){
        const int samples=1<<15;std::vector<float> inputs(samples*8);
        for(int mode:{0,1,2,3}){
            for(int i=0;i<samples;++i)for(int v=0;v<8;++v)inputs[i*8+v]=mode==0?.04f*v:mode==1?0.f:mode==2?.02f*v+.0000001f*i:.04f*v+.001f*(i/64);
            auto measure=[&](bool cached){std::array<infinity::ExactExp2Cache,8> cache;float sum=0;auto t=std::chrono::steady_clock::now();for(int j=0;j<32;++j)for(int i=0;i<samples;++i)for(int v=0;v<8;++v){float x=inputs[i*8+v];sum+=cached?cache[v].get(x):(x==0?1.f:std::exp2(x));}volatile float sink=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();};
            for(int rep=0;rep<5;++rep){double a,b;if(rep%2){b=measure(true);a=measure(false);}else{a=measure(false);b=measure(true);}std::cout<<mode<<","<<a<<","<<b<<","<<100*(1-b/a)<<"%\n";}
        }
    }
}
