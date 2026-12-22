#include "WarmEnsembleProbe.h"
#include <cmath>
#include <iostream>
int main(){
    using namespace infinity;
    for(int variant:{2,3})for(int count=1;count<=16;++count)for(int k=0;k<=100;++k){
        const float blend=float(k)/100.f;
        float sum=0;
        for(int tap=0;tap<count;++tap){
            const float w=WarmEnsembleProbe::weight(tap,count,blend,variant);
            const float p=WarmEnsembleProbe::stereo(tap,count,0,blend,variant);
            if(w<0||std::abs(p)>1.f||!std::isfinite(w)||!std::isfinite(p))return 1;
            sum+=w;
            if(WarmEnsembleProbe::phaseOffset(tap,count,0,0,.5,.3,blend,variant)!=EnsembleUnison::phaseOffset(tap,count,0,0,.5,.3))return 2;
            if(count>=8&&std::abs(p+WarmEnsembleProbe::stereo(count-1-tap,count,0,blend,variant))>1e-6f)return 3;
            if(k==0&&(w!=EnsembleUnison::weight(tap,count,blend)||p!=EnsembleUnison::stereo(tap,count,0)))return 4;
        }
        if(std::abs(sum-1.f)>2e-6f)return 5;
    }
    std::cout<<"Experimental balance weights, phase identity, stereo symmetry and zero blend checked\n";
}
