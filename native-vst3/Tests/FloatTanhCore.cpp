#include "FloatTanh.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <random>
int main(){
    unsigned maxLibm=0,maxReference=0;double maxError=0;
    std::mt19937 rng(123);std::uniform_real_distribution<float> u(-4.f,4.f);
    auto ulps=[](float a,float b){uint32_t p,q;std::memcpy(&p,&a,4);std::memcpy(&q,&b,4);return p>q?p-q:q-p;};
    for(unsigned i=0;i<6000000;++i){
        float x;
        if(i<2500000)x=u(rng);
        else if(i<5000000)x=float(8.*(double(i-2500000)/2499999.-.5));
        else {uint32_t bits=rng();std::memcpy(&x,&bits,4);}
        if(!std::isfinite(x))continue;
        float a=std::tanh(x),b=infinity::floatTanh(x),reference=float(std::tanh(double(x)));
        maxLibm=std::max(maxLibm,ulps(a,b));maxReference=std::max(maxReference,ulps(reference,b));maxError=std::max(maxError,std::abs(double(reference)-b));
        if(std::abs(x)>4.f&&a!=b)return 1;
    }
    if(!std::signbit(infinity::floatTanh(-0.f))||infinity::floatTanh(std::numeric_limits<float>::infinity())!=1.f||!std::isnan(infinity::floatTanh(std::numeric_limits<float>::quiet_NaN())))return 2;
    std::cout<<"6M float tanh inputs, max ULP libm "<<maxLibm<<", double reference "<<maxReference<<", absolute "<<maxError<<"\n";
    if(maxLibm>2||maxReference>2)return 3;
}
