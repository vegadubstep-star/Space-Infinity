#pragma once
#include "BuiltinFrameRead.h"
#include <algorithm>
#include <cmath>
namespace infinity {
// Original clean built-in warped renderer with uniform per-tap scan and warp
// amounts. Immutable table frame views once per stack, exact quality bandwidth
// including PM derivative, same ordered mixing and phase advance. Physical and
// custom tables, PWM drift, per-tap warp/scan and legacy modes keep old path.
struct WarpedFrameRead {
    BuiltinFrameRead band;
    const float* rawFirst=nullptr;
    const float* rawSecond=nullptr;
    static WarpedFrameRead prepare(const float* mip,const float* raw,int family,float scan) noexcept {
        const auto band=BuiltinFrameRead::prepare(mip,family,scan);
        const auto* first=raw+(family*17+std::min(15,int(scan*16)))*512;
        return {band,first,first+512};
    }
    float sample(double phase,double qualityRate) const noexcept {
        // Same conditional wrap (for mode 1/4 phase modulation).
        const double p=phase>=0&&phase<1?phase:phase-std::floor(phase);
        if(qualityRate==0.0) {
            const double x=p*512;
            const int index=int(x),i=index&511,j=(i+1)&511;
            const float f=float(x-index);
            const auto read=[&](const float* t){return t[i]+f*(t[j]-t[i]);};
            const float a=read(rawFirst);
            return band.frameMix==0.f?a:a+(read(rawSecond)-a)*band.frameMix;
        }
        const double bandwidth=std::abs(qualityRate)*1024;
        // Exactly log2(max(1, bandwidth)); skip log2(1) on low-rate taps.
        if(bandwidth<=1.)return band.sampleMip0Wrapped(p);
        const float lod=std::clamp(float(std::log2(bandwidth)),0.f,8.f);
        return band.sampleWrapped(p,lod);
    }
};
template<int Mode>
inline void warpedBuiltinStack(double* phases,const double* ratios,const double* spreads,
    const float* weights,const float* stereo,int count,double rate,double detuneOffset,
    float amount,float modulator,bool samePriorMode,float priorAmount,float priorModulator,
    const WarpedFrameRead& read,float level,float width,float& raw,float& side) noexcept {
    const double shift=double(modulator*amount)*1.5;
    const double derivative=1.5*(double(amount)*modulator-double(priorAmount)*priorModulator);
    const double scale=Mode==2?1.+amount:Mode==3?.5/(.5-.45*amount):1.;
    const double split=.5+.45*amount;
    for(int i=0;i<count;++i){
        const double increment=rate*ratios[i]*(1.0+detuneOffset*spreads[i]);
        auto& position=phases[i];position+=increment;
        if(position<0||position>=1)position-=std::floor(position);
        const float gain=level*weights[i];
        if(gain==0||std::abs(increment)>=.5)continue;
        double q=std::abs(increment),phase=position;
        if constexpr(Mode==1||Mode==4){
            if(samePriorMode)q=std::abs(increment+derivative);
            phase+=shift;
        }else if constexpr(Mode==2){
            q*=scale;
            const double t=position-std::floor(position);
            phase=t<.5?t*(1+amount):.5*(1+amount)+(t-.5)*(1-amount);
        }else if constexpr(Mode==3){
            q*=scale;
            const double t=position-std::floor(position);
            phase=t<split?.5*t/split:.5+.5*(t-split)/(1-split);
        }
        q=std::min(.499,q);
        const float sample=read.sample(phase,q);
        raw+=sample*gain;
        if(width>0)side+=sample*gain*width*stereo[i];
    }
}
inline void renderWarpedBuiltinStack(double* phases,const double* rates,const double* spreads,
 const float* weights,const float* stereo,int count,double rate,double detuneOffset,
 int mode,float amount,float modulator,bool samePriorMode,float priorAmount,float priorModulator,
 const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
    switch(mode){
    case 1: warpedBuiltinStack<1>(phases,rates,spreads,weights,stereo,count,rate,detuneOffset,amount,modulator,samePriorMode,priorAmount,priorModulator,frame,level,width,raw,side);break;
    case 2: warpedBuiltinStack<2>(phases,rates,spreads,weights,stereo,count,rate,detuneOffset,amount,modulator,samePriorMode,priorAmount,priorModulator,frame,level,width,raw,side);break;
    case 3: warpedBuiltinStack<3>(phases,rates,spreads,weights,stereo,count,rate,detuneOffset,amount,modulator,samePriorMode,priorAmount,priorModulator,frame,level,width,raw,side);break;
    case 4: warpedBuiltinStack<4>(phases,rates,spreads,weights,stereo,count,rate,detuneOffset,amount,modulator,samePriorMode,priorAmount,priorModulator,frame,level,width,raw,side);break;
    }
}
}
