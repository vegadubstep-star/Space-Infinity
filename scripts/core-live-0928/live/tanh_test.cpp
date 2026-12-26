#include "FastControlMath.h"
#include <bit>
#include <iostream>
#include <random>
int main(){
    std::mt19937 r(9372538);
    size_t mismatch=0,fall=0;
    for(auto bound:{.1f,1.f,4.f,12.f}){
        std::uniform_real_distribution<float> u(-bound,bound);size_t bad=0,fallback=0;
        for(int n=0;n<250000;++n){float x[8],y[8];for(auto& z:x)z=u(r);
            fallback+=fastcoremath::tanh8(x,y);
            for(int i=0;i<8;++i)bad+=std::bit_cast<uint32_t>(y[i])!=std::bit_cast<uint32_t>(std::tanh(x[i]));}
        std::cout<<"2000000 values +/-"<<bound<<": unequal="<<bad<<" fallback="<<fallback<<'\n';
        mismatch+=bad;fall+=fallback;
    }
    #ifdef CORE_ORIGINAL_LIBM_ONLY
    if(fall!=8000000)return 3;
#endif
    return mismatch?2:0;
}
