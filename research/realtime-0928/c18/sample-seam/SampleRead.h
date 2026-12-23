#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace infinity::sampleread {
// Four-point Hermite interpolation for the explicit fidelity path. No state,
// allocation or look-ahead beyond the selected sample region is required.
inline float cubic(const float* data,int start,int end,double position,bool periodic=false) noexcept {
    const int length=end-start+1;if(length<2)return data[start];
    if(periodic){position=start+std::fmod(position-start,double(length));if(position<start)position+=length;}
    else position=std::clamp(position,double(start),double(end));
    const int index=int(std::floor(position));const float t=float(position-index);
    const auto at=[&](int i){if(periodic){i=start+(i-start)%length;if(i<start)i+=length;}else i=std::clamp(i,start,end);return data[i];};
    const float a=at(index-1),b=at(index),c=at(index+1),d=at(index+2);
    return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));
}
// End-of-one-shot fade measured in output samples, independent of sample
// pitch or host block boundaries. Smoothstep avoids a slope step at either
// end. It affects only the final 1.5 ms of a non-looping sample, not the synth layer.
inline float endFade(double position,int start,int end,double step,double samples) noexcept {
    const double distance=step<0?position-start:end-position;
    if(std::abs(step)<1.e-15||samples<=0)return 1.f;
    const double t=std::clamp(distance/(std::abs(step)*samples),0.0,1.0);
    return float(t*t*(3.0-2.0*t));
}
// A seam which already continues its local slope should not be shortened by
// overlap. In particular this preserves the pitch of smooth periodic bass WAVs.
inline bool smoothSeam(const float* data,int start,int end) noexcept {
    if(end-start<3)return false;
    const float outgoing=data[end]-data[end-1],incoming=data[start+1]-data[start];
    const float error=(data[start]-data[end])-.5f*(outgoing+incoming);
    return std::abs(error)<.00001f+.005f*(std::abs(outgoing)+std::abs(incoming));
}
inline std::array<float,2> loop(const float* left,const float* right,int start,int end,double& position,double fade,bool reverse,int knownSmooth=-1) noexcept {
    if(knownSmooth>=0?knownSmooth!=0:smoothSeam(left,start,end)&&smoothSeam(right,start,end)){
        const double length=std::max(1,end-start+1);position=start+std::fmod(position-start,length);if(position<start)position+=length;
        return {cubic(left,start,end,position,true),cubic(right,start,end,position,true)};
    }
    // Retain overlap timing for unaligned material, but interpolate both taps
    // with the same fidelity as ordinary playback.
    const double length=std::max(1,end-start);fade=std::clamp(fade,0.0,length*.45);
    const double low=reverse?start:start+fade,high=reverse?end-fade:end,span=std::max(1.0,high-low);
    if(position<start||position>end){double x=std::fmod(position-low,span);if(x<0)x+=span;position=low+x;}
    float l=cubic(left,start,end,position),r=cubic(right,start,end,position);
    if(fade>0&&((!reverse&&position>end-fade)||(reverse&&position<start+fade))){
        const double t=reverse?(start+fade-position)/fade:(position-end+fade)/fade;
        const double head=reverse?end-fade+position-start:start+position-end+fade;
        const float blend=float(.5-.5*std::cos(3.14159265358979323846*std::clamp(t,0.0,1.0)));
        l+=(cubic(left,start,end,head)-l)*blend;r+=(cubic(right,start,end,head)-r)*blend;
    }return {l,r};
}
}

