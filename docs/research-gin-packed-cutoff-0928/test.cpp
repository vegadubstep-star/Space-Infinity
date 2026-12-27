#include "GinControlTables0928.h"
#include "GinActualMath0928.h"
#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include <cassert>
#include <limits>
using namespace infinity::gin0928;
int main(){
    control::Tables table;
    constexpr size_t N=1<<20;
    std::vector<float> xs(N);
    std::vector<double> ang(N);
    std::mt19937 rnd(928);std::uniform_real_distribution<float> u(-8,8);std::uniform_real_distribution<double> p(-4*control::Tables::pi,4*control::Tables::pi);
    double worstSin=0,worstRel=0;int unequal=0;
    for(size_t i=0;i<N;i++){xs[i]=u(rnd);ang[i]=p(rnd);auto r=std::exp2(xs[i]);auto v=table.exp2(xs[i]);worstRel=std::max(worstRel,std::abs(double(v-r)/r));unequal+=v!=r;worstSin=std::max(worstSin,std::abs(table.sine(ang[i])-std::sin(ang[i])));}
    assert(worstSin<=2e-8&&worstRel<=2e-7);
    for(auto x:{-8.f,-7.f,-1.f,-0.f,0.f,1.f,7.f,8.f})assert(table.exp2(x)==std::exp2(x));
    volatile double sink=0.;
    for(int arm:{0,1,2,2,1,0}) {double sum=0;const auto start=std::chrono::steady_clock::now();
        for(int repeat=0;repeat<6;repeat++)for(size_t i=0;i<N;i++){
            if(arm==0)sum+=double(std::exp2(xs[i]))*(1.+std::sin(ang[i]));
            else if(arm==1)sum+=double(std::exp2(xs[i]))*(1.+math::sine(ang[i]));
            else sum+=double(table.exp2(xs[i]))*(1.+table.sine(ang[i]));
        }
        sink=sum; std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" sink "<<sink<<"\n";
    }
    std::cout<<"random "<<N<<" worst sine "<<worstSin<<" exp2 relative "<<worstRel<<" float unequal "<<unequal<<"\n";
}
