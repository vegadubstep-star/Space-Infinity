#include "GinHotControl0928.h"
#include "MusicalTail.h"
#include "AnalogueResponse.h"
#include "DriftFast.h"
#include "ExactExp2Cache.h"
#include <iostream>
#include <chrono>
#include <random>
#include <array>
#include <cassert>
#include <cstring>
using namespace infinity;
using namespace infinity::gin0928::hot;
struct Note {
    AnalogueEnvelope amp,filter;
    MusicalTail tail;
    VoiceFilterCoefficients coeff;
    ExactExp2Cache cutoff;
    double life=0;
    float envelope=0,fc=0;
    PreparedNoteKinetics p;
};
struct Inputs {float attack,release,ampScale,decayStep,ampHold,filterScale,filterA,filterD,filterR,filterHold,timing;
               float sustain,filterS,cal,velocity;};
static float tick(Note& n,const Inputs& i,double sr,bool release,bool sub,bool prepared,float cutoff,float moving,
                  float attackMod,float releaseMod,float decayMod) {
    constexpr float attackCurve=.18f,decayCurve=.25f,releaseCurve=.32f,fa=.21f,fd=.3f,fr=.4f;
    const float voiceAttack=std::clamp(attackMod==0?i.attack:i.attack*std::exp2(attackMod*3),0.f,i.ampScale);
    const float voiceRelease=std::max(sub?.006f:.0015f,std::clamp(releaseMod==0?i.release:i.release*std::exp2(releaseMod*2),0.f,i.ampScale));
    const float voiceDecayStep=decayMod==0?i.decayStep:i.decayStep/std::exp2(decayMod*2);
    const float env=prepared?n.filter.nextPrepared(release,sr,i.filterS,fa,fd,fr,n.p.filter):
       n.filter.next(release,sr,std::min(i.filterScale,i.filterA*i.timing),i.filterD*i.timing,i.filterS,
            std::min(i.filterScale,i.filterR*i.timing),i.filterHold*i.timing,fa,fd,fr);
    n.life+=1.7/sr;if(n.life>6.2831853071795864769)n.life-=6.2831853071795864769;
    const float oct=.14f*.07f*float(std::sin(n.life+i.cal*3)+i.cal)+moving*2+env*.8f+(i.velocity-1.f)*.12f+i.cal*.09f;
    const float target=std::clamp(cutoff*n.cutoff.get(oct),20.f,float(sr*.4));
    if(n.fc<=0)n.fc=target;else n.fc+=.004f*(target-n.fc);
    n.coeff.update(n.fc,sr,0,true,true);
    if(release)n.envelope=n.tail.next(n.envelope,prepared?n.p.tailRelease[sub]:std::max(sub?.006f:.0015f,std::min(i.ampScale,voiceRelease*i.timing)),sr,releaseCurve);
    else n.envelope=prepared?n.amp.nextPrepared(false,sr,i.sustain,attackCurve,decayCurve,releaseCurve,n.p.amp[sub]):
        n.amp.next(false,sr,std::min(i.ampScale,voiceAttack*i.timing),std::clamp(float(1.0/(voiceDecayStep*sr))*i.timing,.005f,8.f),i.sustain,
            std::min(i.ampScale,voiceRelease*i.timing),i.ampHold*i.timing,attackCurve,decayCurve,releaseCurve);
    return n.envelope;
}
static void compare(const Note&a,const Note&b){
    auto eq=[](auto x,auto y){assert(x==y);};
    eq(a.life,b.life);eq(a.fc,b.fc);eq(a.envelope,b.envelope);eq(a.cutoff.exponent,b.cutoff.exponent);eq(a.cutoff.ratio,b.cutoff.ratio);
    auto env=[&](const AnalogueEnvelope&a,const AnalogueEnvelope&b){eq(a.phase,b.phase);eq(a.level,b.level);eq(a.stage,b.stage);eq(a.releaseLevel,b.releaseLevel);eq(a.decayLevel,b.decayLevel);eq(a.sustainRate,b.sustainRate);eq(a.sustainSlew,b.sustainSlew);eq(a.cachedCurve,b.cachedCurve);eq(a.cachedK,b.cachedK);eq(a.cachedDenominator,b.cachedDenominator);eq(a.recurrencePhase,b.recurrencePhase);eq(a.recurrenceStep,b.recurrenceStep);eq(a.recurrenceFactor,b.recurrenceFactor);eq(a.recurrenceValue,b.recurrenceValue);eq(a.recurrenceSamples,b.recurrenceSamples);};
    env(a.amp,b.amp);env(a.filter,b.filter);
    eq(a.tail.active,b.tail.active);eq(a.tail.start,b.tail.start);eq(a.tail.curve,b.tail.curve);eq(a.tail.remaining,b.tail.remaining);eq(a.tail.step,b.tail.step);eq(a.tail.update,b.tail.update);
    eq(a.coeff.g,b.coeff.g);eq(a.coeff.onePole,b.coeff.onePole);eq(a.coeff.anchorFrequency,b.coeff.anchorFrequency);eq(a.coeff.anchorOnePole,b.coeff.anchorOnePole);
}
int main(){
    uint64_t ages=0,eligible=0,fall=0;
    for(double rate:{176400.,192000.,384000.})for(int scenario=0;scenario<12;++scenario){
        std::array<Note,24>a{},b{};std::array<Inputs,24> in{};
        const uint32_t routes=scenario%4==0?1u<<4:scenario%4==1?1u<<9:scenario%4==2?1u<<15:(1u<<1)|(1u<<2)|(1u<<25);
        bool use=DurationPlan::make(routes,false).eligible;
        for(int j=0;j<24;++j){auto&i=in[j];i={.005f+.4f*(j%5),.04f+.25f*(j%7),12.f,float(1/(rate*(.05+.04*(j%6)))),.015f*(j%3),12.f,.06f+.01f*j,.15f+.02f*j,.15f+.04f*j,.01f*(j%3),.8f+.013f*j,.42f,.61f,float(j-12)*.05f,.67f};}
        for(int k=0;k<32768;++k)for(int j=0;j<24;++j){
            auto&i=in[j];
            if(k%4096==0){ // actual block refresh with timing change or note generation reset
                i.timing=.75f+.01f*j+.025f*(k/4096);
                if(k%8192==0&&(j+k/8192)%3==0){a[j]={};b[j]={};}
                b[j].p=DurationPlan::prepare(rate,i.timing,i.attack,i.release,i.ampScale,i.decayStep,i.ampHold,true,i.filterScale,i.filterA,i.filterD,i.filterR,i.filterHold);
            }
            const bool rel=k%8192>5000,sub=(j+k/512)%3==0;
            const float move=.21f*float(std::sin(k*.0009)),cutoff=970.f+120.f*move;
            const float am=scenario%4==0?move:0,rm=scenario%4==1?move:0,dm=scenario%4==2?move:0;
            assert(tick(a[j],i,rate,rel,sub,false,cutoff,move,am,rm,dm)==tick(b[j],i,rate,rel,sub,use,cutoff,move,am,rm,dm));
            compare(a[j],b[j]);++ages;if(use)++eligible;else ++fall;
        }
    }
    std::cout<<"full original lifetime/cutoff ages "<<ages<<" eligible "<<eligible<<" fallback "<<fall<<" exact state comparisons "<<ages<<"\n";
    // Paired time on clean held-duration path, no compares in timed region.
    // Synthetic helpers only; no source/render/FX, not callback qualification.
    for(int arm:{0,1,1,0,0,1,1,0}){
        std::array<Note,24> n{};std::array<Inputs,24> in{};
        constexpr double rate=192000.;
        for(int j=0;j<24;++j){auto&i=in[j];i={.005f+.4f*(j%5),.04f+.25f*(j%7),12.f,float(1/(rate*(.05+.04*(j%6)))),.015f*(j%3),12.f,.06f+.01f*j,.15f+.02f*j,.15f+.04f*j,.01f*(j%3),.8f+.013f*j,.42f,.61f,float(j-12)*.05f,.67f};}
        auto start=std::chrono::steady_clock::now();double sum=0;
        for(int k=0;k<131072;++k){float move=.21f*float(std::sin(k*.0009)),cutoff=970.f+120.f*move;
            for(int j=0;j<24;++j){auto&i=in[j];
                if(k%1024==0){i.timing=.75f+.01f*j+.025f*(k/1024%8);if(k%8192==0&&(j+k/8192)%3==0)n[j]={};
                    if(arm)n[j].p=DurationPlan::prepare(rate,i.timing,i.attack,i.release,i.ampScale,i.decayStep,i.ampHold,true,i.filterScale,i.filterA,i.filterD,i.filterR,i.filterHold);}
                sum+=tick(n[j],i,rate,k%8192>5000,(j+k/512)%3==0,arm==1,cutoff,move,0,0,0)+n[j].coeff.onePole;
            }
        }
        std::cout<<"arm "<<arm<<" ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" sum "<<sum<<"\n";
    }

}
