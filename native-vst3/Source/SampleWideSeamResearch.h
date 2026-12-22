#pragma once
#include "SampleFidelity.h"
namespace infinity::sampleread {
// Research-only correction for narrow output-time seams on high-pitched,
// long, misaligned imported loops. The legacy reader has already normalized
// the cursor; this function never writes phase, loop span or loop state.
// Exact 16-tap reader at every trajectory; no decimation/interpolation cut.
inline bool wideSeamResearch(const FidelityLoop& loop,const float* left,const float* right,
    int start,int end,double position,double sourceRate,double internalRate,double step,
    bool reverse,std::array<float,2>& value) noexcept {
    step=std::abs(step);
    if(loop.smooth||!(sourceRate>0.)||!(internalRate>0.)||!(step>0.)||
       !std::isfinite(step)||!std::isfinite(position)||end-start<sourceRate*.07)return false;
    const double pitch=step*internalRate/sourceRate;
    if(!(pitch>1.))return false;
    const double overlap=std::clamp(sourceRate*.0015,0.,double(end-start)*.45);
    const double span=std::max(1.,double(end-start)-overlap);
    const double width=std::max(overlap,std::min(sourceRate*.0015*std::min(8.,pitch),span*.75));
    const double pre=(width+overlap)*.5,post=(width-overlap)*.5;
    const double finish=reverse?start:end,begin=reverse?end-overlap:start+overlap;
    const double dir=reverse?-1.:1.;
    const double before=(position-finish)*dir,after=(position-begin)*dir;
    const bool inBefore=before<=0.&&before>=-pre,inAfter=after>=0.&&after<=post;
    if(!inBefore&&!inAfter)return false;
    const double x=inBefore?before:after;
    const double t=std::clamp((x+pre)/width,0.,1.);
    const float g=float(.5-.5*std::cos(3.14159265358979323846*t));
    const auto read=[&](double at){
        auto z=FidelityReader::stereo(left,right,start,end,at,step);
        if(at<start||at>end){
            const double boundary=at<start?start:end,inward=at<start?1.:-1.;
            const double dx=std::max(.02,step*.125);
            const auto q=FidelityReader::stereo(left,right,start,end,boundary+inward*dx,step);
            const double distance=std::abs(at-boundary);
            const double slope=std::max(std::abs(z[0]-q[0]),std::abs(z[1]-q[1]))/dx;
            const double magnitude=std::max({std::abs(z[0]),std::abs(z[1]),std::abs(q[0]),std::abs(q[1])});
            const double len=std::max(dx,std::min(step*internalRate*.00028,
                slope>1.e-15?3*.17*std::max(magnitude,2*slope*step)/slope:width));
            const double r=std::min(1.,distance/len);
            const float k=float(len*r*(1-r+r*r/3)/dx);
            z[0]+=k*(z[0]-q[0]);z[1]+=k*(z[1]-q[1]);
        }
        return z;
    };
    const auto a=read(finish+dir*x),b=read(begin+dir*x);
    value={a[0]+g*(b[0]-a[0]),a[1]+g*(b[1]-a[1])};
    return true;
}
}
