#pragma once
#include <algorithm>
namespace infinity::tile23 {
// Same arithmetic and same state writes as the production C17 oscillator
// continuations. Immutable inputs explicitly owned by the current frame.
struct OscPostControls {
    int taps, topology, fadeLength;
    float inverseFade, bodyProbe, midProbe, filterMix;
    double tune;
};
template<class Voice,class Pan,class Coeff>
inline void finishA(Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
    float beforeA,float beforeSideA,float voiceSignature,float voiceGain1,float voiceWidth1,
    double freq,bool synthSource,const OscPostControls& c,const Pan& pan,const Coeff& coeff) noexcept {
    if(voiceSignature>0&&voiceGain1>1.e-8f){
        float mid=raw-beforeA,stereo=rawSide-beforeSideA;
        v.signature.oscillator(0,mid,stereo,voiceSignature,c.taps,voiceWidth1>0,coeff,freq*c.tune);
        if(c.bodyProbe>0.f){
            const auto& t=v.signature.tone[0];
            const float h=1-.06f*voiceSignature*std::clamp((c.taps-1)*(1.f/15),0.f,1.f);
            if(voiceWidth1>0.f)stereo+=h*voiceSignature*c.bodyProbe*(t.body[1]-t.low[1]);
            if(c.midProbe>0.f)mid+=h*voiceSignature*c.midProbe*(t.body[0]-t.low[0]);
        }
        raw=beforeA+mid;rawSide=beforeSideA+stereo;
    }
    if(synthSource)v.unisonFades[0].apply(c.topology,beforeA,beforeSideA,raw,rawSide,c.fadeLength,c.inverseFade);
    if(synthSource)pan.apply(raw,rawSide);
    if(synthSource){bypass+=raw*(1-c.filterMix);bypassSide+=rawSide*(1-c.filterMix);raw*=c.filterMix;rawSide*=c.filterMix;}
}
template<class Voice,class Pan,class Coeff>
inline void finishB(Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
    float beforeB,float beforeSideB,float voiceSignature,float voiceGain2,float voiceWidth2,
    double freq,const OscPostControls& c,const Pan& pan,const Coeff& coeff) noexcept {
    {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;
        if(voiceSignature>0&&voiceGain2>1.e-8f)v.signature.oscillator(1,mid,sidePart,voiceSignature,c.taps,voiceWidth2>0,coeff,freq*c.tune);
        if(c.bodyProbe>0.f&&voiceSignature>0&&voiceGain2>1.e-8f){
            const auto& t=v.signature.tone[1];
            const float h=1-.06f*voiceSignature*std::clamp((c.taps-1)*(1.f/15),0.f,1.f);
            if(voiceWidth2>0.f)sidePart+=h*voiceSignature*c.bodyProbe*(t.body[1]-t.low[1]);
            if(c.midProbe>0.f)mid+=h*voiceSignature*c.midProbe*(t.body[0]-t.low[0]);
        }
        pan.apply(mid,sidePart);raw=beforeB+mid;rawSide=beforeSideB+sidePart;}
    v.unisonFades[1].apply(c.topology,beforeB,beforeSideB,raw,rawSide,c.fadeLength,c.inverseFade);
    bypass+=(raw-beforeB)*(1-c.filterMix);bypassSide+=(rawSide-beforeSideB)*(1-c.filterMix);raw=beforeB+(raw-beforeB)*c.filterMix;rawSide=beforeSideB+(rawSide-beforeSideB)*c.filterMix;
}
}
