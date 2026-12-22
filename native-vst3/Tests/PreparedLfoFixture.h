#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace juce { template<class T> T jlimit(T a,T b,T x){return std::clamp(x,a,b);}
template<class T> T jmax(T a,T b){return std::max(a,b);}}
namespace studio {
struct EditableCurve {
    int count=2;std::array<float,33> x{},y{},bend{};
    float value(float phase)const{phase=juce::jlimit(0.0f,1.0f,phase);int b=1;while(b<count-1&&x[size_t(b)]<phase)++b;const int a=b-1;float t=juce::jlimit(0.0f,1.0f,(phase-x[size_t(a)])/juce::jmax(.0001f,x[size_t(b)]-x[size_t(a)]));t=std::pow(t,std::exp2(bend[size_t(a)]*3));return y[size_t(a)]+t*(y[size_t(b)]-y[size_t(a)]);}
};
struct LfoTiming {
    float phase=0,delay=0,rise=0,smooth=0;int direction=0;
    float position(double cycle)const {
        if(direction==2){cycle=std::fmod(cycle+phase,2.0);return float(cycle<=1?cycle:2-cycle);}
        cycle=juce::jlimit(0.0,1.0,cycle)+phase;if(cycle>1)cycle-=std::floor(cycle);
        return direction==1?1-float(cycle):float(cycle);
    }
    float output(const EditableCurve& curve,double cycle,double age,double sr,float& memory)const {
        const float start=curve.value(position(0));
        const float depth=age<delay?0:rise<=0?1:juce::jlimit(0.0f,1.0f,float((age-delay)/rise));
        const float target=start+(curve.value(position(cycle))-start)*depth;
        if(age==0||smooth<=0)memory=target;
        else memory+=(target-memory)*float(1-std::exp(-1.0/(sr*smooth*.001)));
        return memory;
    }
};

// A block-local cache for the audio-rate LFO render. Curves and timing are
// sampled once per render block; no control-rate approximation is introduced.
struct PreparedLfo {
    std::array<float,32> exponents{};
    float start=0, smoothing=0;
    void prepare(const EditableCurve& curve,const LfoTiming& timing,double sr) noexcept {
        for(int i=0;i<curve.count-1;++i)
            exponents[size_t(i)]=std::exp2(curve.bend[size_t(i)]*3);
        start=curve.value(timing.position(0));
        smoothing=timing.smooth>0?float(1-std::exp(-1.0/(sr*timing.smooth*.001))):0.f;
    }
    float value(const EditableCurve& curve,float phase) const noexcept {
        phase=juce::jlimit(0.0f,1.0f,phase);
        int b=1;
        while(b<curve.count-1&&curve.x[size_t(b)]<phase)++b;
        const int a=b-1;
        float t=juce::jlimit(0.0f,1.0f,(phase-curve.x[size_t(a)])/juce::jmax(.0001f,curve.x[size_t(b)]-curve.x[size_t(a)]));
        const float exponent=exponents[size_t(a)];
        if(exponent!=1.f)t=std::pow(t,exponent);
        return curve.y[size_t(a)]+t*(curve.y[size_t(b)]-curve.y[size_t(a)]);
    }
    float output(const EditableCurve& curve,const LfoTiming& timing,double cycle,double age,float& memory) const noexcept {
        const float depth=age<timing.delay?0:timing.rise<=0?1:juce::jlimit(0.0f,1.0f,float((age-timing.delay)/timing.rise));
        const float target=start+(value(curve,timing.position(cycle))-start)*depth;
        if(age==0||timing.smooth<=0)memory=target;
        else memory+=(target-memory)*smoothing;
        return memory;
    }
};

}
