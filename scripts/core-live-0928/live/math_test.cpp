#include "FastControlMath.h"
#include <bit>
#include <random>
#include <iostream>
int main(){
    std::mt19937_64 r(923462);
    std::uniform_real_distribution<double> angle(0.,6.2831853071795864769);
    std::uniform_real_distribution<float> exp(-8,8);
    size_t badS=0,badSub=0,badE=0,fS=0,fSub=0,fE=0;
    for(int n=0;n<250000;++n){
        alignas(32) double phases[8];alignas(32) float e[8],s[8],sub[8],out[8];
        for(int i=0;i<8;++i){phases[i]=angle(r);e[i]=exp(r);}
        fS+=fastcoremath::sine8(phases,s);fSub+=fastcoremath::sine8(phases,sub,.012);fE+=fastcoremath::exp2eight(e,out);
        for(int i=0;i<8;++i){
            badS+=std::bit_cast<uint32_t>(s[i])!=std::bit_cast<uint32_t>(float(std::sin(phases[i])));
            badSub+=std::bit_cast<uint32_t>(sub[i])!=std::bit_cast<uint32_t>(float(.012*std::sin(phases[i])));
            badE+=std::bit_cast<uint32_t>(out[i])!=std::bit_cast<uint32_t>(std::exp2(e[i]));
        }
    }
    std::cout<<"2000000 each: sin unequal "<<badS<<", sub unequal "<<badSub<<", exp2 unequal "<<badE<<"; guard fallback "<<fS<<' '<<fSub<<' '<<fE<<'\n';
    #ifdef CORE_ORIGINAL_LIBM_ONLY
    if(fS!=2000000||fSub!=2000000||fE!=2000000)return 3;
#endif
    return (badS||badSub||badE)?2:0;
}
