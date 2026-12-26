#include "GinNativeSource0928.h"
namespace infinity::gin0928 {
void scalar(const Prepared& p,double* phase,int count,float& mid,float& side)noexcept{
    float l=0,r=0;
    for(int t=0;t<count;++t){
        const double old=phase[t];phase[t]=advance(old,p.delta[t]);
        if(std::abs(p.delta[t])>=.5)continue;
        const float a=tableRead(*p.frame.a,old),b=tableRead(*p.frame.b,old);
        const float x=a+(b-a)*p.frame.fraction;
        l+=x*p.left[t];r+=x*p.right[t];
    }
    mid+=.5f*(l+r);side+=.5f*(l-r);
}
}
