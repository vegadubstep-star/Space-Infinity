#include "GinPackedCutoff0928.h"
#include <random>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <cstring>
#include <cassert>
using namespace infinity::gin0928::cutoff;
int main(){
    std::mt19937 rng(928);std::uniform_real_distribution<float> a(-1,1);
    constexpr int groups=262144;
    std::vector<Inputs> cs(groups);std::vector<std::array<Lane,8>> ls(groups);
    for(int i=0;i<groups;i++){
        cs[i]={6000.f+5500*a(rng),float((i%3==0?44100:i%3==1?48000:96000)*4*.4),.004f,(i%13? .14f:0),.8f,.25f,.5f,.52f,.12f,.73f,.3f,bool(i%2)};
        for(int j=0;j<8;j++)ls[i][j]={(i%17==0?22.:7.5)*double(a(rng)),a(rng),(i%19==0?7.f:1.f)*a(rng),.5f*(1+a(rng)),.5f*(1+a(rng)),a(rng),3500.f+3500.f*a(rng)};
    }
    size_t dif=0;float mx=0,maxOriginalHz=0,maxOriginalRelative=0;for(int i=0;i<groups;i++){Result v[8];eight(cs[i],ls[i].data(),v);for(int j=0;j<8;j++){auto r=scalar(cs[i],ls[i][j]);if(std::memcmp(&r,&v[j],sizeof(r))!=0)++dif;mx=std::max(mx,std::abs(r.smooth-v[j].smooth));
        const auto& c=cs[i];const auto& l=ls[i][j];
        float e=(c.soundLife==0.f?0.f:c.soundLife*.07f*float(std::sin(l.lifePhase+l.calibration*3)+l.calibration))+l.motion*2+l.filterEnvelope*c.filterAmount+(l.velocity-c.velocityCentre)*c.filterVelocity+(c.upgraded?l.calibration*c.character*.09f:0)+l.calibration*c.spread*c.spreadScale;
        if(c.keyTrack>0)e+=l.keyOctaves;
        const float expected=std::clamp(c.fc*std::exp2(e),20.f,c.upper);
        maxOriginalHz=std::max(maxOriginalHz,std::abs(expected-v[j].target));maxOriginalRelative=std::max(maxOriginalRelative,std::abs(expected-v[j].target)/expected);}}
    std::cout<<"lanes "<<groups*8<<" unequal "<<dif<<" max smooth "<<mx<<"\n";
    assert(dif==0);std::cout<<"original max target Hz "<<maxOriginalHz<<" relative "<<maxOriginalRelative<<"\n";assert(maxOriginalRelative<2e-6f);
    volatile float sink=0;
    for(int arm:{0,1,1,0,0,1,1,0}){float sum=0;auto t=std::chrono::steady_clock::now();for(int i=0;i<groups;i++){Result r[8];if(arm==0)for(int j=0;j<8;j++)r[j]=scalar(cs[i],ls[i][j]);else eight(cs[i],ls[i].data(),r);for(auto q:r)sum+=q.smooth;}sink=sum;std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()<<" sum "<<sink<<"\n";}
}
