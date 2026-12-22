#include "PreparedNoteKinetics.h"
#include "PreparedEnvelopeReference.h"
#include "MusicalTail.h"
#include <random>
#include <cstdio>
#include <cstring>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
static bool exact(float a,float b){return std::memcmp(&a,&b,4)==0;}
struct Settings {float timing,attack,release,ampScale,decayStep,ampHold,filterScale,filterA,filterD,filterR,filterHold,sustain,filterSustain;bool declick;};
static Settings make(std::mt19937& r,double sr){
    std::uniform_real_distribution<float> u(0,1);
    return {.8f+.4f*u(r),.0001f+.05f*u(r),.001f+.06f*u(r),.8f+7.2f*u(r),
            float(1./std::max(1.,(.0001+.05*u(r))*sr)),r()%2?.01f*u(r):0.f,
            1.f+7*u(r),.01f*u(r),.025f*u(r),.06f*u(r),r()%2?.01f*u(r):0.f,u(r),u(r),bool(r()%2)};
}
int main(){
    std::mt19937 r(701);uint64_t frames=0;
    for(double sr:{44100.*4,48000.*4,96000.*4}){
        std::array<ReferenceEnvelope,24> af{},aa{};
        std::array<AnalogueEnvelope,24> bf{},ba{};
        std::array<infinity::MusicalTail,24> at{},bt{};
        for(int block=0;block<600;++block){
            std::array<Settings,24> p{};
            std::array<infinity::PreparedNoteKinetics,24> k{};
            for(int i=0;i<24;++i){
                if(block%9==0 || (block+i)%31==0){af[i]={};aa[i]={};bf[i]={};ba[i]={};at[i]={};bt[i]={};}
                p[i]=make(r,sr);const auto& x=p[i];
                k[i]=infinity::PreparedNoteKinetics::make(sr,x.timing,x.attack,x.release,x.ampScale,x.decayStep,x.ampHold,x.declick,x.filterScale,x.filterA,x.filterD,x.filterR,x.filterHold);
            }
            for(int sample=0;sample<512;++sample)for(int i=0;i<24;++i){
                const auto& x=p[i];const auto& q=k[i];const bool release=block%9>=5,hasSub=(sample/57+i)%2!=0;
                const float minRelease=hasSub?.006f:.0015f;
                const float voiceAttack=std::clamp(x.attack,0.f,x.ampScale);
                const float voiceRelease=x.declick?std::max(minRelease,std::clamp(x.release,0.f,x.ampScale)):std::clamp(x.release,0.f,x.ampScale);
                const float decay=std::clamp(float(1./(x.decayStep*sr))*x.timing,.005f,8.f);
                const float referenceFilter=af[i].next(release,sr,std::min(x.filterScale,x.filterA*x.timing),x.filterD*x.timing,x.filterSustain,std::min(x.filterScale,x.filterR*x.timing),x.filterHold*x.timing,.08f,.1f,-.08f);
                const float candidateFilter=bf[i].nextPrepared(release,sr,x.filterSustain,.08f,.1f,-.08f,q.filter);
                const float referenceAmp=aa[i].next(release,sr,std::min(x.ampScale,voiceAttack*x.timing),decay,x.sustain,std::min(x.ampScale,voiceRelease*x.timing),x.ampHold*x.timing,.13f,.1f,-.12f);
                const float candidateAmp=ba[i].nextPrepared(release,sr,x.sustain,.13f,.1f,-.12f,q.amp[hasSub]);
                const float referenceTail=release?at[i].next(referenceAmp,std::max(minRelease,std::min(x.ampScale,voiceRelease*x.timing)),sr,-.12f):referenceAmp;
                const float candidateTail=release?bt[i].next(candidateAmp,q.tailRelease[hasSub],sr,-.12f):candidateAmp;
                if(!exact(referenceFilter,candidateFilter)||!exact(referenceAmp,candidateAmp)||!exact(referenceTail,candidateTail)){std::fprintf(stderr,"note kinetics mismatch %llu\n",(unsigned long long)frames);return 1;}
                ++frames;
            }
        }
    }
    std::printf("exact %llu combined filter/amp/tail frames, variable sub/hold/curve/rate/reset/automation at block boundaries\n",(unsigned long long)frames);
}
