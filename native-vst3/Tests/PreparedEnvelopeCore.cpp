#include "AnalogueCircuit.h"
#include "PreparedEnvelopeReference.h"
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <array>
#include <random>
#include <cstring>
#include <algorithm>
#include <numeric>
#include <vector>
#include <limits>
static bool eq(const AnalogueEnvelope& a,const ReferenceEnvelope& b) {
#define E(x) if(std::memcmp(&a.x,&b.x,sizeof(a.x))!=0)return false
    E(phase);E(sustainRate);E(level);E(releaseLevel);E(decayLevel);E(sustainSlew);E(stage);
    E(cachedCurve);E(cachedK);E(cachedDenominator);E(recurrencePhase);E(recurrenceStep);E(recurrenceFactor);E(recurrenceValue);E(recurrenceSamples);
#undef E
    return true;
}
struct Parameters {float a,d,s,r,h,ac,dc,rc;bool released;};
static volatile float sink;
static void parity(){
    std::mt19937 r(123);std::uniform_real_distribution<float> unit(0,1), curve(-1,1);
    uint64_t n=0,prepared=0;
    for(double sr:{44100.*4,48000.*4,96000.*4,44100.,48000.,96000.}){
        std::array<AnalogueEnvelope,24> a{},d{};
        std::array<ReferenceEnvelope,24> b{};
        std::array<Parameters,24> p{};
        for(int block=0;block<1000;++block){
            const bool staticTime=block%5!=0;
            for(int i=0;i<24;++i){
                if(block%17==0 || (block+i)%43==0){a[i]={};b[i]={};d[i]={};}
                const float scale=block%7==0?0.0001f:.02f;
                p[i]={scale*unit(r),scale*unit(r),unit(r),scale*unit(r),block%3?0.f:scale*unit(r),curve(r),curve(r),curve(r),block%17>9};
                if(block%13==0)p[i].ac=p[i].dc=p[i].rc=-.5f;
            }
            std::array<AnalogueEnvelope::PreparedTimes,24> t;
            for(int i=0;i<24;++i)t[i]=AnalogueEnvelope::PreparedTimes::make(sr,p[i].a,p[i].d,p[i].r,p[i].h);
            for(int sample=0;sample<256;++sample)for(int i=0;i<24;++i){
                auto& x=p[i];if(!staticTime){x.a=unit(r)*.003f;x.d=unit(r)*.005f;x.r=unit(r)*.005f;x.h=unit(r)*.001f;}
                const float original=b[i].next(x.released,sr,x.a,x.d,x.s,x.r,x.h,x.ac,x.dc,x.rc);
                const float dynamic=d[i].next(x.released,sr,x.a,x.d,x.s,x.r,x.h,x.ac,x.dc,x.rc);
                const float candidate=staticTime?a[i].nextPrepared(x.released,sr,x.s,x.ac,x.dc,x.rc,t[i]):a[i].next(x.released,sr,x.a,x.d,x.s,x.r,x.h,x.ac,x.dc,x.rc);
                if(std::memcmp(&original,&candidate,4)||std::memcmp(&original,&dynamic,4)||!eq(a[i],b[i])||!eq(d[i],b[i])){std::fprintf(stderr,"parity failed %llu rate %g block %d sample %d voice %d\n",(unsigned long long)n,sr,block,sample,i);std::exit(1);}
                ++n;prepared+=staticTime;
            }
        }
    }
    std::printf("Exact %.0f frames, %.0f prepared, dynamic fallback and all recurrence state exact\n",double(n),double(prepared));
}
template<bool prepared> double trial(int voices,int scenario){
    using clock=std::chrono::steady_clock;
    constexpr int blocks=1000, samples=512;const double sr=192000.;
    std::array<ReferenceEnvelope,24> a{};
    std::array<AnalogueEnvelope,24> b{};
    std::array<Parameters,24> p{};
    float sum=0;
    const auto start=clock::now();
    for(int block=0;block<blocks;++block){
        std::array<AnalogueEnvelope::PreparedTimes,24> t{};
        for(int i=0;i<voices;++i){
            // Deliberately reset/release over the block series, with one
            // continuous late tail case and an already-silent-filter case.
            if(block%80==0){if constexpr(prepared)b[i]={};else a[i]={};}
            const float d=1.f+.003f*i;
            p[i]={.04f*d,.03f*d,.75f,.12f*d,.012f*d,.14f,.11f,-.13f,block%80>45};
            if(scenario==1)p[i]={.02f*d,.003f*d,.9f,1.8f*d,0,.14f,.11f,-.13f,block%80>15};
            if(scenario==2)p[i]={.5f*d,1.f*d,.9f,.01f*d,0,.14f,.11f,-.13f,block%80>10};
            if constexpr(prepared)t[i]=AnalogueEnvelope::PreparedTimes::make(sr,p[i].a,p[i].d,p[i].r,p[i].h);
        }
        for(int s=0;s<samples;++s)for(int i=0;i<voices;++i){
            const auto& x=p[i];
            if constexpr(prepared)sum+=b[i].nextPrepared(x.released,sr,x.s,x.ac,x.dc,x.rc,t[i]);
            else sum+=a[i].next(x.released,sr,x.a,x.d,x.s,x.r,x.h,x.ac,x.dc,x.rc);
        }
    }
    sink=sum;return std::chrono::duration<double,std::milli>(clock::now()-start).count();
}
int main(int argc,char** argv){
    if(argc==1){parity();return 0;}
    for(int n:{1,4,8,24})for(int c:{0,1,2}){
        std::array<double,4> a{},b{};
        for(int i=0;i<4;++i){if(i%2==0){a[i]=trial<false>(n,c);b[i]=trial<true>(n,c);}else{b[i]=trial<true>(n,c);a[i]=trial<false>(n,c);}}
        std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
        const double old=(a[1]+a[2])*.5, now=(b[1]+b[2])*.5;
        std::printf("%d,%d,%.4f,%.4f,%.3f\n",n,c,old,now,100*(old-now)/old);std::fflush(stdout);
    }
}
