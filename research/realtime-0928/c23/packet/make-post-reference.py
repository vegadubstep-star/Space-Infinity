from pathlib import Path
s=Path('original-post-lambdas.txt').read_text()
a=s.index('        const auto finishOscA=')
s=s[a:]
out='''#pragma once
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
'''+s+'''    if(osc==0)finishOscA(v,raw,rawSide,bypass,bypassSide,before,beforeSide,amount,gain,width,freq);
    else finishOscB(v,raw,rawSide,bypass,bypassSide,before,beforeSide,amount,gain,width,freq);
}
}
'''
Path('OriginalPost23.h').write_text(out)
