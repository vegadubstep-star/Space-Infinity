// Current shared reciprocal reference against bounded full positive stack;
// actual processor benchmarks remain separate. Alternating ABBA.
#include "../Source/NativeEdgeQuality.h"
#include <array>
#include <chrono>
#include <iostream>
#include <random>
using namespace infinity::nativeedge;
struct Stack{
    std::array<double,16> phase,rate,inv;
    std::array<float,16> gain,pan;
    double pitch,maxRatio;
};
int main(){
    prepare();std::mt19937_64 rng(928);std::uniform_real_distribution<double> u(0,1);
    std::cout<<"profile,note,pulse,repeat,positive_dispatch,ms,mid,side\n";
    for(bool clean:{false,true})for(int note:{48,60,72,84,96})for(bool pulse:{false,true}){
        const auto& t=table(clean);
        std::array<Stack,48> original{};
        const double base=440*std::pow(2.,(note-69)/12.)/48000;
        for(size_t j=0;j<original.size();++j){
            auto& a=original[j];a.pitch=base*std::pow(2.,((j%8)*.54)/12.);
            for(int k=0;k<16;++k){
                a.phase[k]=u(rng);a.rate[k]=std::pow(2.,(((k/15.)-.5)*.6)/12.);
                a.inv[k]=1./a.rate[k];a.maxRatio=std::max(a.maxRatio,a.rate[k]);a.gain[k]=.5f+.03f*k;a.pan[k]=.15f*(k-7);
            }
        }
        for(int rep=0;rep<4;++rep)for(int mode:{rep%2,(rep+1)%2}){
            auto stacks=original;float mid=0,side=0;
            const auto start=std::chrono::steady_clock::now();
            for(int n=0;n<2400;++n){
                const double motion=1.+double(n%240)*1.e-7;
                for(auto& a:stacks){
                    const double pitch=a.pitch*motion;
                    if(mode&&(!pulse||pitch*a.maxRatio*t.radius<.48)){
                        if(pulse)renderPositive16<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                        else renderPositive16<false>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),pitch,.48,.12f,.9f,mid,side);
                    }else if(pulse)renderSharedStack<true>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),16,pitch,.48,.12f,.9f,mid,side);
                    else renderSharedStack<false>(t,a.phase.data(),a.rate.data(),a.inv.data(),a.gain.data(),a.pan.data(),16,pitch,.48,.12f,.9f,mid,side);
                }
            }
            const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            std::cout<<clean<<','<<note<<','<<pulse<<','<<rep<<','<<mode<<','<<ms<<','<<mid<<','<<side<<'\n';
        }
    }
}
