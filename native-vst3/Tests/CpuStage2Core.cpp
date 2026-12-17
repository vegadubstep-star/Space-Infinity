#include "../Source/ActiveVoiceWork.h"
#include "../Source/DelayTailActivity.h"
#include "../Source/UnisonPulseFast.h"
#include "../Source/CharacterFilters.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <memory>
#include <chrono>

#ifdef COMPARE_BASELINE
namespace baseline {
#include "../baseline/AnalogueCircuit.h"
#include "../baseline/CharacterFilters.h"
}
#endif

namespace {
uint32_t rng=0x32A87F03u;
float random01(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return float(rng>>8)/16777215.f;}
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
void difference(float a,float b,double& maximum){
    require(std::isfinite(a)&&std::isfinite(b),"nonfinite DSP result");
    maximum=std::max(maximum,double(std::abs(a-b)));
}
void voices(){
    constexpr size_t N=24;
    infinity::ActiveVoiceWork<N> work;
    std::array<int,N> state{},expected{},actual{};
    auto rebuild=[&](int sample){work.rebuild(sample,[&](size_t i){return state[i]!=0;});};
    auto flush=[&](int sample){
        work.accrueIdle(sample,[&](size_t i,int count){actual[i]+=count;});
        require(actual==expected,"idle counter differs");actual={};expected={};
    };
    for(int block=0;block<200;++block){
        rebuild(0);
        for(int s=0;s<1024;++s){
            if(random01()<.045f){
                flush(s);for(int n=0;n<3;++n)state[size_t(random01()*23.999f)]=int(random01()*2.999f);
                rebuild(s);
            }
            std::array<size_t,N> reference{},ordered{};size_t count=0,used=0;
            for(size_t i=0;i<N;++i)if(state[i])reference[count++]=i;else ++expected[i];
            for(size_t slot=0;slot<work.count;){
                const auto index=work.indices[slot];
                if(!state[index]){work.retire(slot,s);continue;}
                ordered[used++]=index;++slot;
            }
            require(used==count&&reference==ordered,"voice ordering or active set differs");
            if(random01()<.1f)state[size_t(random01()*23.999f)]=0;
        }
        flush(1024);
    }
}
void tails(){
    infinity::DelayTailActivity tail;tail.prepare(128);
    require(tail.ringQuiet(),"initial ring not quiet");
    tail.written(0,.5f);
    for(int i=0;i<127;++i){require(!tail.ringQuiet(),"early tail cutoff");tail.written(0,0);}
    require(!tail.ringQuiet(),"early tail cutoff");tail.written(0,0);
    require(tail.ringQuiet(),"tail never suspends");
    tail.written(0,std::numeric_limits<float>::quiet_NaN());
    require(!tail.ringQuiet(),"nonfinite data must not sleep");
    tail.prepare(128);tail.written(1.e-11f,0);require(!tail.ringQuiet(),"audible data must wake");
}
double pulse(){
    double error=0;
#if defined(__SSE2__) || defined(_M_X64)
    for(int i=0;i<200000;++i){
        double phases[]{random01(),random01()},rates[]{.6+random01()*.8,.6+random01()*.8};
        double spread[]{random01()*2-1,random01()*2-1},reference[]{phases[0],phases[1]};
        double rate=(random01()*2-1)*.3,detune=(random01()*2-1)*.1,step[2];float output[2],edge=random01();
        require(infinity::advancePulsePair(phases,rates,spread,rate,detune,edge,step,output),"unexpected fast path fallback");
        for(int n=0;n<2;++n){
            const double inc=rate*rates[n]*(1+detune*spread[n]);
            reference[n]+=inc;reference[n]-=std::floor(reference[n]);
            require(std::abs(reference[n]-phases[n])<1.e-15&&std::abs(inc-step[n])<1.e-15,"phase mismatch");
            difference(infinity::plainPulse(reference[n],inc,edge),output[n],error);
        }
    }
    double phases[]{.2,.3},rates[]{1,1},spread[]{0,0},step[2];float output[2];
    require(!infinity::advancePulsePair(phases,rates,spread,3.,0.,1.,step,output),"out-of-range step should fall back");
    require(phases[0]==.2&&phases[1]==.3,"fallback altered phase");
#endif
    require(error<=1.e-6,"pulse parity exceeded tolerance");return error;
}
std::array<double,3> filters(){
    AnalogueLadder left,right;
    AcidResonantFilter acidLeft,acidRight;
    auto characterLeft=std::make_unique<infinity::CharacterFilter>();
    auto characterRight=std::make_unique<infinity::CharacterFilter>();
#ifdef COMPARE_BASELINE
    baseline::AnalogueLadder refL,refR;
    baseline::AcidResonantFilter refAL,refAR;
    auto refCL=std::make_unique<baseline::infinity::CharacterFilter>();
    auto refCR=std::make_unique<baseline::infinity::CharacterFilter>();
#else
    AnalogueLadder refL,refR;
    AcidResonantFilter refAL,refAR;
    auto refCL=std::make_unique<infinity::CharacterFilter>();
    auto refCR=std::make_unique<infinity::CharacterFilter>();
#endif
    std::array<double,3> error{};
    for(int i=0;i<80000;++i){
        const float l=random01()*2-1,r=random01()*2-1;
        const double g=.001+.95*random01();const float resonance=.94f*random01(),drive=.25f+random01()*1.75f,bass=.25f;
        const auto& c=left.prepare(g,resonance,drive,bass);
        difference(left.processPrepared(l,c),refL.process(l,g,resonance,drive,bass),error[0]);
        difference(right.processPrepared(r,c),refR.process(r,g,resonance,drive,bass),error[0]);
        const auto& a=acidLeft.prepare(g,resonance,drive);
        difference(acidLeft.processPrepared(l,a),refAL.process(l,g,resonance,drive),error[1]);
        difference(acidRight.processPrepared(r,a),refAR.process(r,g,resonance,drive),error[1]);
        infinity::CharacterFilter::Settings settings;
        settings.mode=7+(i/10000)%8;settings.cutoff=20+18000*random01();settings.resonance=resonance;
        settings.vowel=random01()*4;settings.morph=random01();settings.sampleRate=192000;
#ifdef COMPARE_BASELINE
        baseline::infinity::CharacterFilter::Settings ref{settings.mode,settings.cutoff,settings.resonance,settings.vowel,settings.morph,settings.sampleRate,settings.bassRetention};
#else
        auto ref=settings;
#endif
        characterLeft->prepareCoefficients(settings);
        difference(characterLeft->processPrepared(l,settings,*characterLeft),refCL->process(l,ref),error[2]);
        difference(characterRight->processPrepared(r,settings,*characterLeft),refCR->process(r,ref),error[2]);
    }
    require(error[0]<=1.e-6&&error[1]<=1.e-6&&error[2]<=1.e-6,"stereo filter parity exceeded tolerance");
    return error;
}
}
int main(){
    try{
        voices();tails();const auto p=pulse();const auto f=filters();
        std::cout<<"PASS: active-voice accounting (204800 samples); delay-tail wake/suspend; pulse pair max difference "<<p
                 <<"; stereo ladder/acid/character max difference "<<f[0]<<", "<<f[1]<<", "<<f[2]<<"\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
