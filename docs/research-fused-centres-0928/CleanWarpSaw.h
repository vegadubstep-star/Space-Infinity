#pragma once
#include "NativeEdgeQuality.h"
// Standalone research ONLY. Not selected in the actual processor.
// Mathematical clean saw shape 0, uniform mirror or PWM. No FM, scan,
// sub, sample or nonlinear equivalence implied. All periodic overlaps.
namespace warpstudy {
struct Ramp {
    static constexpr int res=infinity::nativeedge::StepTable::resolution;
    static constexpr int radius=infinity::nativeedge::StepTable::cleanRadius;
    static constexpr int points=radius*res;
    std::array<float,points+2> values{};
    explicit Ramp(const infinity::nativeedge::StepTable& step) noexcept {
        double acc=0;
        for(int i=points-1;i>=0;--i){
            acc-=.5*(double(step.data()[i])+step.data()[i+1])/res;
            values[i]=float(acc);
        }
    }
    float at(double d,double extent,double inv) const noexcept {
        if(d>=extent)return 0.f;
        const double x=std::min(d*inv,double(points));
        const int i=int(x);const float f=float(x-i);
        return values[i]+f*(values[i+1]-values[i]);
    }
    float periodic(double p,double extent,double inv) const noexcept {
        const double opp=1-p;
        if(extent<=.5)return at(std::min(p,opp),extent,inv);
        if(extent<=1.)return at(p,extent,inv)+at(opp,extent,inv);
        float sum=0.f;
        for(double x=p;x<extent;x+=1)sum+=at(x,extent,inv);
        for(double x=opp;x<extent;x+=1)sum+=at(x,extent,inv);
        return sum;
    }
};
struct Shape {
    double split,A,B;
    static Shape prepare(int mode,double amount) noexcept {
        if(mode==2)return {.5,2*(1+amount),2*(1-amount)};
        const double s=.5+.45*amount;
        return {s,1/s,1/(1-s)};
    }
    float at(const Ramp& ramp,const infinity::nativeedge::StepTable& table,double p,double step) const noexcept {
        if(!(step<.5&&step>=0))return 0.f;
        const float raw=float(p<split?A*p-1:A*split+B*(p-split)-1);
        if(step<1.e-300)return raw;
        const double inv=Ramp::res/step,extent=Ramp::radius*step;
        double q=p-split;if(q<0)q+=1;
        const float edge=infinity::nativeedge::edgePositive(table,p,extent,1/step);
        return raw-edge+float((A-B)*step)*(ramp.periodic(p,extent,inv)-ramp.periodic(q,extent,inv));
    }
};
}
