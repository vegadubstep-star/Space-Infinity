// Isolate and test scheduling invariants with actual Infinity helper classes.
// This is not the actual processor renderBlock or a callback benchmark.
#include "LfoFrameMemo.h"
#include "SharedVoiceControls.h"
#include "ExactExp2Cache.h"
#include "MusicalTail.h"
#include "AnalogueCircuit.h"
#include "AnalogueResponse.h"
#include <vector>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <iostream>
#include <tuple>
#include <limits>
#include <cmath>

using namespace infinity;
constexpr size_t N=24,T=32;
struct Prefix {
    LfoFrameMemo::D phase{},age{};
    LfoFrameMemo::F memory{};
    AnalogueEnvelope amp,filter;
    MusicalTail tail;
    VoiceFilterCoefficients coeff;
    ExactExp2Cache exp;
    float env=0,sub=0,fc=150;
    double subPhase=0;
    bool released=false;
};
struct Suffix {std::array<double,2> svf{};AnalogueColour colour;double phase=0;float last=0;};
struct Note { Prefix control; Suffix audio; };
struct Packet {float env,sub,rawSub,ga,gb,widthA,widthB,fc,res;double g,freq;};
struct Memo {LfoFrameMemo lfo;SharedVoiceControls controls;bool valid=false;};
struct State {std::array<Note,N> notes{};ExactExp2Cache common;uint64_t memoHits=0;};
static bool bits(float a,float b){return std::memcmp(&a,&b,sizeof(a))==0;}
static bool bits(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
template<class T,size_t S> static bool same(const std::array<T,S>& a,const std::array<T,S>& b){for(size_t i=0;i<S;++i)if(!bits(a[i],b[i]))return false;return true;}
static void eq(const AnalogueEnvelope&a,const AnalogueEnvelope&b){
    assert(bits(a.phase,b.phase)&&bits(a.sustainRate,b.sustainRate)&&bits(a.level,b.level)&&bits(a.releaseLevel,b.releaseLevel)&&bits(a.decayLevel,b.decayLevel)&&bits(a.sustainSlew,b.sustainSlew)&&a.stage==b.stage);
    assert(bits(a.cachedCurve,b.cachedCurve)&&bits(a.cachedK,b.cachedK)&&bits(a.cachedDenominator,b.cachedDenominator)&&bits(a.recurrencePhase,b.recurrencePhase)&&bits(a.recurrenceStep,b.recurrenceStep)&&bits(a.recurrenceFactor,b.recurrenceFactor)&&bits(a.recurrenceValue,b.recurrenceValue)&&a.recurrenceSamples==b.recurrenceSamples);
}
static void eq(const Prefix&a,const Prefix&b){
    assert(same(a.phase,b.phase)&&same(a.age,b.age)&&same(a.memory,b.memory));eq(a.amp,b.amp);eq(a.filter,b.filter);
    assert(a.tail.active==b.tail.active&&bits(a.tail.start,b.tail.start)&&bits(a.tail.curve,b.tail.curve)&&bits(a.tail.remaining,b.tail.remaining)&&bits(a.tail.step,b.tail.step)&&a.tail.update==b.tail.update);
    assert(bits(a.coeff.g,b.coeff.g)&&bits(a.coeff.onePole,b.coeff.onePole)&&bits(a.coeff.anchorFrequency,b.coeff.anchorFrequency)&&bits(a.coeff.anchorG,b.coeff.anchorG)&&bits(a.coeff.anchorOnePole,b.coeff.anchorOnePole));
    assert(bits(a.exp.exponent,b.exp.exponent)&&bits(a.exp.ratio,b.exp.ratio)&&bits(a.env,b.env)&&bits(a.sub,b.sub)&&bits(a.fc,b.fc)&&bits(a.subPhase,b.subPhase)&&a.released==b.released);
}
static void eq(const Suffix&a,const Suffix&b){assert(same(a.svf,b.svf)&&same(a.colour.memory,b.colour.memory)&&same(a.colour.input,b.colour.input)&&same(a.colour.output,b.colour.output)&&bits(a.phase,b.phase)&&bits(a.last,b.last));}

static Packet prefix(State& s,size_t k,size_t age,double sr,int scenario,Memo& memo){
    auto& p=s.notes[k].control;
    LfoFrameMemo::F lfo{};LfoFrameMemo::Routes routes{};
    const bool memoHit=memo.lfo.restore(p.phase,p.age,p.memory,lfo,routes);
    if(memoHit)++s.memoHits;
    else {
        memo.lfo.begin(p.phase,p.age,p.memory);
        for(size_t j=0;j<3;++j){
            const float v=float(std::sin(p.phase[j]*6.283185307179586));
            p.memory[j]+=.003f*(v-p.memory[j]);lfo[j]=p.memory[j];
            p.phase[j]+=(.23+.31*j)/sr;if(p.phase[j]>=1.)p.phase[j]-=1.;p.age[j]+=1./sr;
        }
        routes[1]=lfo[0]*.2f;routes[4]=lfo[1]*.12f;routes[9]=lfo[2]*.2f;routes[16]=lfo[0]*.24f;
        routes[12]=lfo[1]*.1f;routes[13]=lfo[2]*.15f;
        memo.lfo.end(p.phase,p.age,p.memory,lfo,routes);
    }
    const bool localEnv=(scenario&1)!=0;
    if(localEnv)routes[1]+=p.env*.5f;
    const VoiceControlInputs in{.025f,.8f,20.f,float(1/(sr*.025)),.68f,float(1/(sr*.12)),.02f,.5f,.85f,.9f,.2f,.8f,.7f,.4f,sr};
    // The real processor only caches controls where the LFO state proves the
    // inputs shared. Independent env routes must take the noncached path.
    if(localEnv||!memoHit||!memo.valid){memo.controls=SharedVoiceControls::prepare(in,routes);memo.valid=true;}
    const auto& c=memo.controls;
    const float fenv=p.filter.next(p.released,sr,.013f,.09f,.63f,.7f,.005f,.3f,.21f,.35f);
    const float exp=(scenario&2)?routes[1]+fenv*.5f+float(k)*.001f:routes[1];
    const float base=180.f+float((age/64)%19)*35.f;
    const float target=base*p.exp.getShared(exp,s.common);
    p.fc+=.003f*(target-p.fc);
    p.coeff.update(p.fc,sr,1,true,true);
    if(p.released)p.env=p.tail.next(p.env,c.release(true,p.sub>1.e-5f),sr,.4f);
    else p.env=p.amp.next(false,sr,c.attack,.12f,c.sustain,c.release(true,p.sub>1.e-5f),0.f,.26f,.45f,.51f);
    const float targetSub=(scenario&4)?(.4f+.2f*lfo[0]):0.f;
    p.sub+=.002f*(targetSub-p.sub);
    const double freq=110.*std::pow(2.,(double(k%12)+double(lfo[1])*.025)/12.);
    p.subPhase+=freq*.5/sr;if(p.subPhase>=1.)p.subPhase-=1.;
    const float sub=subVoltage(p.sub,c.synthMix.a+c.synthMix.b)*subBody(float(std::sin(6.283185307179586*p.subPhase)));
    return {p.env,p.sub,sub,c.synthMix.a,c.synthMix.b,c.widthA,c.widthB,p.fc,c.resonance,p.coeff.g,freq};
}
static float suffix(Note& n,const Packet& p,double sr,const AnalogueColourSettings& colour){
    auto& a=n.audio;
    a.phase+=p.freq/sr;if(a.phase>=1.)a.phase-=1.;
    const float tone=(float(std::sin(6.283185307179586*a.phase))*p.ga+float(std::cos(6.283185307179586*a.phase))*p.gb)*mainVoltageHeadroom(p.sub,p.ga+p.gb)+p.rawSub;
    const float out=analogueSvf(tone,p.g,1.4142f-p.res*1.34f,a.svf.data())[0]*p.env*.14f;
    return a.last=a.colour.process(out,colour,0);
}
int main(){
    uint64_t ages=0,checks=0,memo=0;
    for(double sr:{176400.,192000.,384000.})for(int scenario=0;scenario<8;++scenario){
        State a,b;
        for(size_t k=0;k<N;++k)for(size_t j=0;j<3;++j){a.notes[k].control.phase[j]=(scenario&2)?double(k%3)*.03+j*.12:double(k/8)*.03+j*.12;a.notes[k].control.age[j]=double(k/8)*.003;}
        b=a;const auto col=AnalogueColourSettings::make(.22f,.2f,.15f,.1f,sr);
        for(size_t tile=0;tile<256;++tile){
            const size_t n=1+(tile*23)%T;
            if(tile==127)for(size_t k=0;k<16;++k){a.notes[k].control.released=b.notes[k].control.released=true;}
            std::array<std::array<float,N>,T> outA{},outB{};
            for(size_t base=0;base<N;base+=8){
                for(size_t j=0;j<n;++j){Memo m;
                    for(size_t k=base;k<base+8;++k)outA[j][k]=suffix(a.notes[k],prefix(a,k,tile*T+j,sr,scenario,m),sr,col);
                }
                std::array<std::array<Packet,8>,T> packets;
                std::array<Memo,T> m;
                for(size_t i=0;i<8;++i)for(size_t j=0;j<n;++j)packets[j][i]=prefix(b,base+i,tile*T+j,sr,scenario,m[j]);
                for(size_t j=0;j<n;++j)for(size_t i=0;i<8;++i)outB[j][base+i]=suffix(b.notes[base+i],packets[j][i],sr,col);
            }
            for(size_t j=0;j<n;++j){float ma=0,mb=0;for(size_t k=0;k<N;++k){assert(bits(outA[j][k],outB[j][k]));ma+=outA[j][k];mb+=outB[j][k];++ages;}assert(bits(ma,mb));}
            for(size_t k=0;k<N;++k){eq(a.notes[k].control,b.notes[k].control);eq(a.notes[k].audio,b.notes[k].audio);++checks;}
            assert(a.memoHits==b.memoHits);
        }
        memo+=a.memoHits;
    }
    std::cout<<"actual helper scheduling fixture exact: "<<ages<<" note ages, "<<checks<<" complete numeric state checks, "<<memo<<" age-local memo hits\n";
}
