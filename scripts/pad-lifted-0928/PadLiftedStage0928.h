#pragma once
// Research-only bounded time-axis SIMD; retains all original sample ages.
#include "AnalogueCircuit.h"
#include "AnalogueResponse.h"
#include "SignatureVoicing.h"
#include "PostVoiceSoA.h"
#include "FloatTanh.h"
#include <tuple>
#include <algorithm>
#include <array>
namespace padlift0928 {
constexpr int capacity=256;
struct Age {
    float raw,side,sub,bypass,bypassSide,foundation;
    float fc,pole,res,mod5,level,centre;
    bool ready;
};
struct alignas(32) Pair {float v[2*capacity];void set(int j,float x){v[2*j]=v[2*j+1]=x;}};
struct DriveTape {Pair gain,norm,wet,enabled;void set(int j,const infinity::MusicalDrive& d,bool on){gain.set(j,d.gain);norm.set(j,d.normalisation);wet.set(j,d.wet);enabled.set(j,on&&d.amount!=0.f?1.f:0.f);}};
struct ColourTape {
    Pair active,distort,gain,bias,centre,norm,memory,slew,dc,wet,shapeWet;
    void set(int j,const AnalogueColourSettings& c,bool apply){active.set(j,c.active&&apply?1.f:0.f);distort.set(j,c.distort?1.f:0.f);gain.set(j,c.gain);bias.set(j,c.bias);centre.set(j,c.centre);norm.set(j,c.normalisation);memory.set(j,c.memory);slew.set(j,c.memorySlew);dc.set(j,c.dcCoefficient);wet.set(j,c.wet);shapeWet.set(j,c.shapeWet);}
};
struct SignatureTape {Pair amount,wetPre,wetPost;void set(int j,float a){amount.set(j,a);wetPre.set(j,a);wetPost.set(j,a*.14f);}};
struct Scratch {float delta[2*capacity],history[2*capacity],fed[2*capacity];};
struct Controls {
    SignatureTape sig;DriveTape drive;ColourTape colour,voltage;
    bool doSig=false,doDrive=false,doColour=false,doVoltage=false;
    // Built once from the actual chronological shared context, before publication.
    template<class Frames>void prepare(const Frames& frames,int n,bool refined){
        doSig=doDrive=doColour=doVoltage=false;
        for(int j=0;j<n;++j){const auto& f=*frames[size_t(j)];
            const float a=std::get<16>(f),blend=std::get<23>(f);
            const auto& d=std::get<57>(f);const bool driveOn=refined&&std::get<10>(f)>0.f;
            const auto& c=std::get<62>(f);const auto& v=std::get<63>(f);
            sig.set(j,a);drive.set(j,d,driveOn);colour.set(j,c,blend<.999999f);voltage.set(j,v,blend>.000001f);
            doSig|=a>0.f;doDrive|=driveOn&&d.amount!=0.f;
            doColour|=c.active&&blend<.999999f;doVoltage|=v.active&&blend>.000001f;
        }
    }
};
struct alignas(32) NoteScratch {std::array<Age,capacity> age;float lr[2*capacity],voltage[2*capacity];Scratch scratch;};
void signature(float*,int,Scratch&,float*,const SignatureTape&,const infinity::SignatureCoefficients&,bool) noexcept;
void drive(float*,int,const DriveTape&) noexcept;
void colour(float*,int,Scratch&,AnalogueColour&,const ColourTape&) noexcept;

// Real processor's mode0 downstream, all recurrence steps chronological.
// Inputs are already rendered at the original 4x chronological ages, with
// exact original local env/controls and raw accumulator. No future MIDI.
// All shared values come from the original immutable frame tuple.
template<class Frames,class Results,class Voice,class Secondary,class Running>
bool render(const Frames& frames,int n,const Controls& tape,NoteScratch& w,
            Voice& v,infinity::postsoa::OwnedBank& post,Results& out,
            const infinity::SignatureCoefficients& signatureCoefficients,
            const Secondary& secondary,bool stereoFilters,bool voiced,bool matchFilter,bool refined,bool studioFlow,
            double dcCoefficient,float driveAmount,Running running) noexcept {
    auto& lr=w.lr;auto& volt=w.voltage;
    if(tape.doSig){
        for(int j=0;j<n;++j){const auto& a=w.age[size_t(j)];const bool on=tape.sig.amount.v[2*j]>0;
            lr[2*j]=on?a.raw+a.side:a.raw;lr[2*j+1]=on?a.raw-a.side:a.side;}
        signature(lr,n,w.scratch,v.signature.pre.dc.data(),tape.sig,signatureCoefficients,false);
        for(int j=0;j<n;++j){auto& a=w.age[size_t(j)];if(tape.sig.amount.v[2*j]>0){a.raw=.5f*(lr[2*j]+lr[2*j+1]);a.side=.5f*(lr[2*j]-lr[2*j+1]);}}
    }
    for(int j=0;j<n;++j){
        if(!running())return false;
        auto& a=w.age[size_t(j)];const auto& f=*frames[size_t(j)];
        const float character=std::get<14>(f),warmthDrive=std::get<34>(f),warmthBias=std::get<35>(f);
        const float warmthCentre=std::get<36>(f),warmthScale=std::get<37>(f);
        float raw=a.raw,rawSide=a.side;
        constexpr float sourceCircuitScale=1.f; // original synth-only route
        if(character>0.f){
            if(stereoFilters){const float l=(infinity::floatTanh((raw+rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale,r=(infinity::floatTanh((raw-rawSide)*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*((l+r)*.5f-raw);rawSide+=character*((l-r)*.5f-rawSide);}
            else{const float warmed=(infinity::floatTanh(raw*sourceCircuitScale*warmthDrive+warmthBias)-warmthCentre)*warmthScale/sourceCircuitScale;raw+=character*(warmed-raw);rawSide+=character*(infinity::floatTanh(rawSide*sourceCircuitScale*warmthDrive)*warmthScale/sourceCircuitScale-rawSide);}
        }
        // Even if configured drive is zero, original positive route has
        // a rounded M/S -> L/R -> M/S conversion, so do not skip it.
        const float preFilterDrive=std::get<10>(f);
        if(preFilterDrive>0.f&&!refined){
            const auto saturate=[&](float x){return std::tanh(x*std::get<58>(f))*std::get<59>(f)+(studioFlow?(x-std::tanh(x))*(1-preFilterDrive):0);};
            const float l=saturate(raw+rawSide),r=saturate(raw-rawSide);raw=.5f*(l+r);rawSide=.5f*(l-r);
        }
        const bool pass=refined&&preFilterDrive>0.f;
        lr[2*j]=pass?(raw+rawSide)*sourceCircuitScale:raw;
        lr[2*j+1]=pass?(raw-rawSide)*sourceCircuitScale:rawSide;
    }
    if(tape.doDrive)drive(lr,n,tape.drive);
    for(int j=0;j<n;++j){
        if(!running())return false;
        const auto& a=w.age[size_t(j)];const auto& f=*frames[size_t(j)];
        auto& result=out[size_t(j)];
        const float character=std::get<14>(f),voiceSignature=std::get<16>(f);
        const bool pass=refined&&std::get<10>(f)>0.f;
        float raw=lr[2*j],rawSide=lr[2*j+1];
        if(pass){const float l=raw/1.f,r=rawSide/1.f;raw=.5f*(l+r);rawSide=.5f*(l-r);}
        v.cutoff+=a.pole*(raw*(1+a.res*.7f)-v.cutoff);
        float filtered=v.cutoff;
        v.stereoSide+=a.pole*(rawSide*(stereoFilters?1+a.res*.7f:1)-v.stereoSide);
        float filteredSide=v.stereoSide;
        if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,0,a.res,a.fc,signatureCoefficients);
        v.secondaryFilter.process(filtered,filteredSide,secondary);
        if(character>0.f){
            float channels[]{filtered+filteredSide,filtered-filteredSide};
            for(size_t c=0;c<2;++c){const float input=channels[c];channels[c]=input-v.dcInput[c]+dcCoefficient*v.dcOutput[c];v.dcInput[c]=input;v.dcOutput[c]=channels[c];}
            filtered=.5f*(channels[0]+channels[1]);filteredSide=.5f*(channels[0]-channels[1]);
        }
        if(a.mod5!=0.f){
            const float ratio=(1.f+9.f*std::clamp(driveAmount+.45f*a.mod5,0.f,1.f))/(1.f+9.f*driveAmount);
            filtered=std::tanh(filtered*ratio);filteredSide=std::tanh(filteredSide*ratio);
        }
        float body=filtered+a.sub+a.bypass;
        if(a.foundation!=0)body+=a.foundation;
        const float voltageL=body+filteredSide+a.bypassSide,voltageR=body-filteredSide-a.bypassSide;
        if(matchFilter){float inputMid=raw+a.sub+a.bypass;if(a.foundation!=0)inputMid+=a.foundation;
            const double powerWeight=double(a.level)*a.level;
            result.inputPower+=powerWeight*(inputMid*inputMid+(rawSide+a.bypassSide)*(rawSide+a.bypassSide));
            result.outputPower+=powerWeight*(double(voltageL)*voltageL+double(voltageR)*voltageR)*.5;
        }
        lr[2*j]=voltageL*a.level;lr[2*j+1]=voltageR*a.level;volt[2*j]=voltageL;volt[2*j+1]=voltageR;
    }
    if(!running())return false;
    if(tape.doColour)colour(lr,n,w.scratch,v.colour,tape.colour);
    if(!running())return false;
    if(tape.doVoltage)colour(volt,n,w.scratch,v.voltageColour,tape.voltage);
    for(int j=0;j<n;++j){
        if(!running())return false;
        const auto& a=w.age[size_t(j)];const auto& f=*frames[size_t(j)];
        const float blend=std::get<23>(f);
        if(blend>.000001f){
            const float l=volt[2*j]*(a.level/1.f),r=volt[2*j+1]*(a.level/1.f);
            lr[2*j]+=blend*(l-lr[2*j]);lr[2*j+1]+=blend*(r-lr[2*j+1]);
        }
        infinity::postsoa::Controls postControls(std::get<16>(f),std::get<17>(f));
        postControls.signature=false; // own postDc recurrence follows separately
        infinity::postsoa::scalarOwnedOne(post,0,lr[2*j],lr[2*j+1],a.centre,voiced,postControls,signatureCoefficients);
    }
    if(!running())return false;
    if(tape.doSig)signature(lr,n,w.scratch,post.postDc.data(),tape.sig,signatureCoefficients,true);
    for(int j=0;j<n;++j){
        if(!running())return false;
        const auto& f=*frames[size_t(j)];
        float l=lr[2*j],r=lr[2*j+1];const float voiceStereo=std::get<21>(f);
        if(voiceStereo>0){
            const float balance=voiceStereo*std::clamp(v.calibration.tuneA,-1.f,1.f);
            l*=1-balance;r*=1+balance;
        }
        // Actual owned route nativeCircuitOnset=false and pressureFade==0.
        if(v.declickRemaining>0){const float t=1-float(v.declickRemaining)/float(v.declickLength);l=l*t+v.tailL*(1-t);r=r*t+v.tailR*(1-t);--v.declickRemaining;}
        v.lastL=l;v.lastR=r;auto& result=out[size_t(j)];result.l=l;result.r=r;result.written=true;
    }
    return true;
}
}
