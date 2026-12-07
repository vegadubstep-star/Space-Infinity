#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace infinity {
// Stereo-linked, attenuation-only matching for the main saturation stage.
// Compare the same pre/post samples; never lift silence or add make-up gain.
struct SaturationLevelMatch {
    double inPower=0,outPower=0,pole=1,attack=1,release=1;float gain=1;
    void prepare(double rate){inPower=outPower=0;gain=1;pole=-std::expm1(-1/(rate*.025));attack=-std::expm1(-1/(rate*.002));release=-std::expm1(-1/(rate*.045));}
    std::array<float,2> process(float left,float right,float wetLeft,float wetRight,float minimumGain,bool active){
        if(!active){inPower=outPower=0;gain=1;return {wetLeft,wetRight};}
        const double dry=.5*(double(left)*left+double(right)*right),wet=.5*(double(wetLeft)*wetLeft+double(wetRight)*wetRight);
        const bool fresh=inPower<1e-16&&outPower<1e-16;
        inPower+=pole*(dry-inPower);outPower+=pole*(wet-outPower);
        const float wanted=std::clamp(float(std::sqrt((inPower+1e-24)/(outPower+1e-24))),std::clamp(minimumGain,0.f,1.f),1.f);
        if(fresh)gain=wanted;else gain+=float(wanted<gain?attack:release)*(wanted-gain);
        gain=std::max(gain,minimumGain);
        return {wetLeft*gain,wetRight*gain};
    }
};
}
