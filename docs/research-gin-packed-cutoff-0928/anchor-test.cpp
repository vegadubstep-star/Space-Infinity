#include "GinControlAnchor0928.h"
#include "GinActualMath0928.h"
#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include <cassert>
using namespace infinity::gin0928;
int main(){
    constexpr size_t count=1<<18,notes=24;
    std::vector<float> xs(count*notes);std::vector<double> ang(count*notes);
    std::mt19937 rnd(928);std::uniform_real_distribution<double> u(-3.,3.);
    double worstS=0,worstR=0;
    std::array<control::Anchor,notes> ratio;std::array<control::LifeSine,notes> life;
    auto compare=[&](int n,float x,double a){
        float v=ratio[n].ratio(x),r=std::exp2(x);
        worstR=std::max(worstR,std::abs(double(v-r)/r));worstS=std::max(worstS,std::abs(life[n].sine(a)-std::sin(a)));
    };
    for(size_t i=0;i<count;i++)for(size_t n=0;n<notes;n++){
        auto p=i*notes+n;double t=i/192000.,a=std::fmod(1.7*t+.05*n,6.283185307179586);
        // Realistic continuous modulation, varied ages, and discrete re-anchor jumps.
        xs[p]=float(.12*n+.4*std::sin(a+.01*n)+((i/10039+n/8)%3)*.3-2);
        ang[p]=a+double(n%7)*.34;compare(n,xs[p],ang[p]);
    }
    for(int i=0;i<1000000;i++){int n=i%notes;compare(n,float(u(rnd)),u(rnd)*4);}
    assert(worstR<=2e-7&&worstS<=1e-12);
    volatile double sink=0;
    for(int arm:{0,1,1,0,0,1,1,0}){
        std::array<control::Anchor,notes> rr;std::array<control::LifeSine,notes> ss;
        auto start=std::chrono::steady_clock::now();double sum=0.;
        for(size_t i=0;i<count;i++)for(size_t n=0;n<notes;n++){
            auto p=i*notes+n;
            if(arm==0)sum+=double(std::exp2(xs[p]))*(1.+math::sine(ang[p]));
            else sum+=double(rr[n].ratio(xs[p]))*(1.+ss[n].sine(ang[p]));
        }
        sink=sum;std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" checksum "<<sink<<"\n";
    }
    std::cout<<"smooth "<<count*notes<<" random 1000000 worst relative exp2 "<<worstR<<" worst sine "<<worstS<<"\n";
}
