#pragma once
#include "OscPost23.h"
#include <array>
// Original C17 lambda bodies verbatim; aliases below recreate their exact
// inputs without a JUCE dependency. Only the source dispatch is replaced.
namespace infinity::renderdispatch {
template<bool SynthOnly,class Voice> int sourceOf(const Voice& v) {return SynthOnly?0:v.source;}
}
namespace reference23 {
template<class Voice,class Pan,class Coeff>
void post(Voice& v,int osc,float& raw,float& rawSide,float& bypass,float& bypassSide,float before,float beforeSide,
    float amount,float gain,float width,double freq,const std::array<infinity::tile23::OscPostControls,2>& controls,
    const std::array<Pan,2>& sourcePanGains,const Coeff& signatureCoefficients) {
    constexpr bool SynthOnly=false;
    struct Geometry {int total;};
    const Geometry stackGeometry[2]={{controls[0].taps},{controls[1].taps}};
    const int unisonTopology[2]={controls[0].topology,controls[1].topology};
    const int topologyFadeLength=controls[0].fadeLength;
    const float inverseTopologyFade=controls[0].inverseFade;
    const double tune1=controls[0].tune,tune2=controls[1].tune;
    const float bodyProbeA=controls[0].bodyProbe,bodyProbeB=controls[1].bodyProbe,
        midProbeA=controls[0].midProbe,midProbeB=controls[1].midProbe;
    const float live[7]={0,0,0,0,0,controls[0].filterMix,controls[1].filterMix};
        const auto finishOscA=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeA,float beforeSideA,float voiceSignature,
                                  float voiceGain1,float voiceWidth1,double freq){
            if(voiceSignature>0&&voiceGain1>1.e-8f){
                float mid=raw-beforeA,stereo=rawSide-beforeSideA;
                v.signature.oscillator(0,mid,stereo,voiceSignature,stackGeometry[0].total,voiceWidth1>0,signatureCoefficients,freq*tune1);
                if(bodyProbeA>0.f){
                    const auto& t=v.signature.tone[0];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[0].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth1>0.f)stereo+=h*voiceSignature*bodyProbeA*(t.body[1]-t.low[1]);
                    if(midProbeA>0.f)mid+=h*voiceSignature*midProbeA*(t.body[0]-t.low[0]);
                }
                raw=beforeA+mid;rawSide=beforeSideA+stereo;
            }
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)
                v.unisonFades[0].apply(unisonTopology[0],beforeA,beforeSideA,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0)sourcePanGains[0].apply(raw,rawSide);
            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){bypass+=raw*(1-live[5]);bypassSide+=rawSide*(1-live[5]);raw*=live[5];rawSide*=live[5];}
        };
        const auto finishOscB=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeB,float beforeSideB,float voiceSignature,
                                  float voiceGain2,float voiceWidth2,double freq){
            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;
                if(voiceSignature>0&&voiceGain2>1.e-8f)v.signature.oscillator(1,mid,sidePart,voiceSignature,stackGeometry[1].total,voiceWidth2>0,signatureCoefficients,freq*tune2);
                if(bodyProbeB>0.f&&voiceSignature>0&&voiceGain2>1.e-8f){
                    const auto& t=v.signature.tone[1];
                    const float h=1-.06f*voiceSignature*std::clamp((stackGeometry[1].total-1)*(1.f/15),0.f,1.f);
                    if(voiceWidth2>0.f)sidePart+=h*voiceSignature*bodyProbeB*(t.body[1]-t.low[1]);
                    if(midProbeB>0.f)mid+=h*voiceSignature*midProbeB*(t.body[0]-t.low[0]);
                }
                sourcePanGains[1].apply(mid,sidePart);raw=beforeB+mid;rawSide=beforeSideB+sidePart;}
            v.unisonFades[1].apply(unisonTopology[1],beforeB,beforeSideB,raw,rawSide,topologyFadeLength,inverseTopologyFade);
            bypass+=(raw-beforeB)*(1-live[6]);bypassSide+=(rawSide-beforeSideB)*(1-live[6]);raw=beforeB+(raw-beforeB)*live[6];rawSide=beforeSideB+(rawSide-beforeSideB)*live[6];
        };
    if(osc==0)finishOscA(v,raw,rawSide,bypass,bypassSide,before,beforeSide,amount,gain,width,freq);
    else finishOscB(v,raw,rawSide,bypass,bypassSide,before,beforeSide,amount,gain,width,freq);
}
}
