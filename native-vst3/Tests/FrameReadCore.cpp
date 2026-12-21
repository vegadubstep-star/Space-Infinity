#include "../Source/BuiltinFrameRead.h"
#include <vector>
#include <random>
#include <iostream>
#include <cmath>
#include <stdexcept>
#include <chrono>
static float general(const float* mips,int family,double phase,float position,float lod){
    const float framePosition=position*16;
    const int firstFrame=std::min(15,int(framePosition));
    const float frameMix=framePosition-firstFrame;
    const double x=((phase>=0&&phase<1)?phase:phase-std::floor(phase))*512;
    const int index=int(x),i=index&511,j=(i+1)&511;
    const float phaseMix=float(x-index);
    const auto sampleTable=[&](const float* table){return table[i]+phaseMix*(table[j]-table[i]);};
    const int low=int(lod);const float lodMix=lod-low;
    const auto frameValue=[&](int frame){
        const auto* table=mips+((family*17+frame)*9+low)*512;
        const float first=sampleTable(table);
        if(lodMix==0.f)return first;
        return first+(sampleTable(table+512)-first)*lodMix;
    };
    const float first=frameValue(firstFrame);
    if(frameMix==0.f)return first;
    return first+(frameValue(firstFrame+1)-first)*frameMix;
}
int main(){
 std::vector<float> bank(51*17*9*512);
 std::mt19937 rng(18);std::uniform_real_distribution<float> u(0,1);for(auto& x:bank)x=2*u(rng)-1;
 for(int i=0;i<200000;++i){
    int family=int(rng()%51);float position=i%3==0?0.f:i%3==1?1.f:u(rng);
    float lod=i%4==0?8.f:i%4==1?0.f:u(rng)*8.f;
    double phase=std::min(double(u(rng)),.999999999);
    auto frame=infinity::BuiltinFrameRead::prepare(bank.data(),family,position);
    if(general(bank.data(),family,phase,position,lod)!=frame.sampleWrapped(phase,lod))
        throw std::runtime_error("built-in immutable frame parity failure");
 }
 std::cout<<"200000 exact built-in prepared-frame interpolation parity cases PASS\n";
}
