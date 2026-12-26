#include "MusicalTail.h"
#include <random>
#include <iostream>
#include <cstdint>
#include <cstdlib>
bool guard(const infinity::MusicalTail& t,double sr,int len) {
    if(!t.active||!std::isfinite(t.remaining)||!std::isfinite(t.step)||!std::isfinite(t.start)||
       !std::isfinite(t.curve)||t.step<0.||t.remaining<0.||t.remaining>1.||
       t.curve<.15f||t.curve>.90f||t.start<=0.f)return false;
    const double step=std::max(t.step,1./std::max(1.,double(.0015f)*sr));
    const double remaining=t.remaining-double(len)*step-1.e-9;
    return remaining>0.&&double(t.start)*remaining*remaining*(1.-double(t.curve))>.00031;
}
int main(){
    std::mt19937_64 gen(928);std::uniform_real_distribution<double>u(0.,1.);
    uint64_t selected=0,excluded=0,steps=0,fail=0;
    for(int k=0;k<1000000;++k){
        const double sr=(k%3==0?176400.:k%3==1?192000.:384000.);
        const int len=4+int(gen()%61);
        infinity::MusicalTail t;t.active=true;t.start=float(u(gen));t.curve=float(.15+.75*u(gen));
        t.remaining=u(gen);t.step=1./std::max(1.,sr*double(float(.0015+30*u(gen))));t.update=int(gen()%32);
        if(!guard(t,sr,len)){++excluded;continue;}
        ++selected;
        for(int j=0;j<len;++j){
            float dur=j%2?.0015f:float(.0015+30*u(gen));
            const float a=t.next(t.start,dur,sr,0.f);
            ++steps;if(!(a>=.0003f)){++fail;break;}
        }
    }
    std::cout<<"selected,excluded,steps,fail\n"<<selected<<','<<excluded<<','<<steps<<','<<fail<<'\n';
    return fail?1:0;
}
