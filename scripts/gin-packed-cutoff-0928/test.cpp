#include "GinPackedCutoff0928.h"
#include <random>
#include <vector>
#include "ExactExp2Cache.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <cstring>
#include <cassert>
using namespace infinity::gin0928::cutoff;
// Chronological control recurrence, independently moving 24 lanes, 3 rates,
// repeated visible generation resets, shared/unsupported scalar ages and exact
// cache untouched on packed ages. Not a processor/audio or envelope fixture.
static void chronology(){
    constexpr double twoPi=6.28318530717958647692;
    uint64_t compared=0,packedAges=0,scalarAges=0,cacheChecks=0;
    float worstHz=0,worstRelative=0;
    for(double sr:{176400.,192000.,384000.}){
        std::array<Lane,24> ref{},vec{},exact{};
        std::array<infinity::ExactExp2Cache,24> rc{},vc{},ec{};
        infinity::ExactExp2Cache rcohort,vcohort;
        for(int age=0;age<65536;++age){
            Inputs c{2500.f+1800.f*float(std::sin(age*.00091)),float(sr*.4),
                float(1-std::exp(-1/(sr*.0015))),age%3173<80?0.f:.14f,.8f,.25f,.5f,.52f,.12f,.73f,.3f,true};
            for(int j=0;j<24;++j){
                if(age%8192==0&&(j+age/8192)%3==0){
                    ref[j]={.17*j,.035f*float(j-12),0.f,0.f,.68f,.02f*float(j-12),0.f};
                    vec[j]=exact[j]=ref[j];rc[j]={};vc[j]={};ec[j]={};
                }
                auto advance=[&](Lane& l){
                    l.lifePhase+=1.7/sr;if(l.lifePhase>twoPi)l.lifePhase-=twoPi;
                    l.motion=.8f*float(std::sin(age*.00041+j*.27));
                    l.filterEnvelope=std::min(1.f,float(age%8192)/4150.f);
                    l.keyOctaves=.02f*float(j-12)+.13f*float(std::sin(age*.00057+j*.1));
                };
                advance(ref[j]);advance(vec[j]);advance(exact[j]);
            }
            for(int first=0;first<24;first+=8){
                Result packed[8];const bool enabled=(age+first/8)%47!=0;
                if(enabled)eight(c,vec.data()+first,packed);
                for(int k=0;k<8;k++){
                    const int j=first+k;
                    const auto r=scalar(c,ref[j]);
                    const auto old=vc[j];
                    Result got=enabled?packed[k]:scalar(c,vec[j]);
                    auto a=r;
                    // The original scalar cache is used only on rejected
                    // groups. Both bounded lanes use the original exact exp2
                    // for those ages; stored ratio/key must be unchanged
                    // on accepted groups.
                    if(!enabled){
                        const float t=std::clamp(c.fc*rc[j].getShared(r.octave,rcohort),20.f,c.upper);
                        a={r.octave,t,ref[j].smooth<=0?t:ref[j].smooth+c.smoothing*(t-ref[j].smooth)};
                        const float u=std::clamp(c.fc*vc[j].getShared(got.octave,vcohort),20.f,c.upper);
                        got={got.octave,u,vec[j].smooth<=0?u:vec[j].smooth+c.smoothing*(u-vec[j].smooth)};
                        ++scalarAges;
                    }else{
                        assert(std::memcmp(&old,&vc[j],sizeof(old))==0);++cacheChecks;++packedAges;
                    }
                    assert(std::memcmp(&a,&got,sizeof(a))==0);
                    assert(std::memcmp(&rc[j],&vc[j],sizeof(rc[j]))==0);
                    ref[j].smooth=a.smooth;vec[j].smooth=got.smooth;
                    const auto q=scalar(c,exact[j]);
                    const float t=std::clamp(c.fc*ec[j].get(q.octave),20.f,c.upper);
                    exact[j].smooth=exact[j].smooth<=0?t:exact[j].smooth+c.smoothing*(t-exact[j].smooth);
                    worstHz=std::max(worstHz,std::abs(exact[j].smooth-got.smooth));
                    worstRelative=std::max(worstRelative,std::abs(exact[j].smooth-got.smooth)/std::max(20.f,exact[j].smooth));
                    ++compared;
                }
            }
        }
    }
    std::cout<<"chronological lane ages "<<compared<<" packed "<<packedAges<<" scalar fallback "<<scalarAges<<" untouched cache checks "<<cacheChecks<<" max smooth Hz "<<worstHz<<" relative "<<worstRelative<<"\n";
    assert(compared==uint64_t(65536)*24*3 && packedAges>0 && scalarAges>0 && worstRelative<2e-5f);
}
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
    chronology();
    volatile float sink=0;
    for(int arm:{0,1,1,0,0,1,1,0}){float sum=0;auto t=std::chrono::steady_clock::now();for(int i=0;i<groups;i++){Result r[8];if(arm==0)for(int j=0;j<8;j++)r[j]=scalar(cs[i],ls[i][j]);else eight(cs[i],ls[i].data(),r);for(auto q:r)sum+=q.smooth;}sink=sum;std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()<<" sum "<<sink<<"\n";}
}
