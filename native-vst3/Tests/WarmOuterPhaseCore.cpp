#include "WarmEnsembleProbe.h"
#include <iostream>
#include <cmath>
int main(){
    using W=infinity::WarmEnsembleProbe;using E=infinity::EnsembleUnison;
    for(int v:{4,5,6})if(W::atDetune(v,0.f)!=0||W::atDetune(v,.75f)!=v)return 6;
    for(int v:{4,5,6})for(int n=1;n<=16;++n)for(int step=0;step<=100;++step){
        const float blend=step*.01f;
        for(int g=0;g<4;++g){
            double sum=0;
            for(int i=0;i<n;++i){
                sum+=W::weight(i,n,blend,v);
                for(int o=0;o<2;++o){
                    const double before=E::phaseOffset(i,n,g,o,.43f,.17),after=W::phaseOffset(i,n,g,o,.43f,.17,blend,v);
                    if((o==0||step==0||n<8||E::isCentre(i,n))&&before!=after){std::cerr<<"unexpected phase edit\n";return 1;}
                    if(!std::isfinite(after)||std::abs(after)>1.)return 2;
                    if(n>=8){
                        const double a=W::phaseOffset(i,n,g,o,0.,0.,blend,v),b=W::phaseOffset(n-1-i,n,g,o,0.,0.,blend,v);
                        if(std::abs(a+b)>1e-12)return 3;
                        const double oldr=before-E::phaseOffset(i,n,g,o,0.,0.),newr=after-a;
                        if(std::abs(oldr-newr)>1e-12)return 4;
                    }
                }
            }
            if(std::abs(sum-1.)>2e-6){std::cerr<<"gain sum "<<sum<<'\n';return 5;}
        }
    }
    std::cout<<"1–16 taps, 101 blends, 4 groups, center/A/zero-blend phase identity, symmetry and random term checks passed\n";
}
