#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace infinity {
// Signature is an authored, modest voicing circuit, not a model of a
// particular commercial oscillator. Rate-dependent coefficients are shared
// by the whole synth. No extra oscillators, allocations or oversamplers.
struct SignatureCoefficients {
    float lower=0,upper=0,air=0,bass=0,dc=0;
    void prepare(double sampleRate) noexcept {
        const auto pole=[&](double hz){return float(-std::expm1(-6.283185307179586*hz/std::max(1.,sampleRate)));};
        lower=pole(175);upper=pole(650);air=pole(6200);bass=pole(150);dc=pole(9);
    }
};

// Only neutral (zero) contour controls get the authored default curves.
// A user-specified contour, including a linear contour, takes precedence.
inline float signatureCurve(float authored,float base,float amount,int stage,bool amp) noexcept {
    if(authored!=0.f||amount<=0.f)return authored+base;
    constexpr float ampOffset[]{.13f,.10f,-.12f},filterOffset[]{.08f,.10f,-.08f};
    return base+amount*(amp?ampOffset[stage]:filterOffset[stage]);
}
// Sub-cent calibrated wandering. Linearized exp2 is accurate within
// 0.001 cent over this bounded range; existing drift remains unchanged.
inline double signatureDrift(float amount,float drift,float calibration) noexcept {
    const double cents=amount*(.70*drift+.35*calibration);
    return 1.+cents*(.69314718055994530942/1200.);
}
struct SignatureVoice {
    struct Tone {
        std::array<float,4> low{},body{},air{};
        void process(float& mid,float& side,float amount,float headroom,bool hasWidth,const SignatureCoefficients& c) noexcept {
#if defined(__SSE2__) || defined(_M_X64)
            if(hasWidth){
                const auto x=_mm_setr_ps(mid,side,0,0);
                auto advance=[&] (std::array<float,4>& state,float pole){
                    auto z=_mm_loadu_ps(state.data());z=_mm_add_ps(z,_mm_mul_ps(_mm_set1_ps(pole),_mm_sub_ps(x,z)));
                    _mm_storeu_ps(state.data(),z);return z;
                };
                const auto lo=advance(low,c.lower),hi=advance(body,c.upper),top=advance(air,c.air);
                auto tilt=_mm_add_ps(_mm_mul_ps(_mm_set1_ps(.095f),_mm_sub_ps(hi,lo)),_mm_mul_ps(_mm_setr_ps(.025f,-.475f,.025f,.025f),lo));
                tilt=_mm_sub_ps(tilt,_mm_mul_ps(_mm_set1_ps(.055f),_mm_sub_ps(x,top)));
                const auto y=_mm_mul_ps(_mm_set1_ps(headroom),_mm_add_ps(x,_mm_mul_ps(_mm_set1_ps(amount),tilt)));
                mid=_mm_cvtss_f32(y);side=_mm_cvtss_f32(_mm_shuffle_ps(y,y,_MM_SHUFFLE(1,1,1,1)));return;
            }
#endif
            auto run=[&](float x,std::size_t i){
                low[i]+=c.lower*(x-low[i]);body[i]+=c.upper*(x-body[i]);air[i]+=c.air*(x-air[i]);
                return headroom*(x+amount*(.095f*(body[i]-low[i])+(.025f-(i==1?.5f:0.f))*low[i]-.055f*(x-air[i])));
            };
            mid=run(mid,0);
            if(hasWidth)side=run(side,1);else low[1]=body[1]=air[1]=0;
        }
    };
    struct Colour {
        std::array<float,4> dc{};
        void process(float& l,float& r,float amount,const SignatureCoefficients& c,bool post) noexcept {
            // Unity derivative near zero, smooth asymmetric bend. Limit the
            // correction input for extreme resonance, not the dry waveform.
            const float scale=post?1.f/.14f:1.f,wet=amount*(post?.14f:1.f);
            const float asym=post?.016f:.035f,odd=post?.040f:.095f,makeup=post?.012f:.028f;
#if defined(__SSE2__) || defined(_M_X64)
            const auto dry=_mm_setr_ps(l,r,0,0);
            const auto x=_mm_mul_ps(dry,_mm_set1_ps(scale));
            const auto t=_mm_max_ps(_mm_set1_ps(-4.f),_mm_min_ps(_mm_set1_ps(4.f),x)),sq=_mm_mul_ps(t,t);
            const auto delta=_mm_div_ps(_mm_mul_ps(sq,_mm_sub_ps(_mm_set1_ps(asym),_mm_mul_ps(_mm_set1_ps(odd),t))),
                                        _mm_add_ps(_mm_set1_ps(1),_mm_mul_ps(_mm_set1_ps(.45f),sq)));
            auto z=_mm_loadu_ps(dc.data());z=_mm_add_ps(z,_mm_mul_ps(_mm_set1_ps(c.dc),_mm_sub_ps(delta,z)));_mm_storeu_ps(dc.data(),z);
            const auto correction=_mm_add_ps(_mm_sub_ps(delta,z),_mm_mul_ps(_mm_set1_ps(makeup),x));
            const auto y=_mm_add_ps(dry,_mm_mul_ps(_mm_set1_ps(wet),correction));
            l=_mm_cvtss_f32(y);r=_mm_cvtss_f32(_mm_shuffle_ps(y,y,_MM_SHUFFLE(1,1,1,1)));
#else
            auto run=[&](float& dry,std::size_t i){
                const float x=dry*scale,t=std::clamp(x,-4.f,4.f),sq=t*t,delta=sq*(asym-odd*t)/(1+.45f*sq);
                dc[i]+=c.dc*(delta-dc[i]);dry+=wet*(delta-dc[i]+makeup*x);
            };
            run(l,0);run(r,1);
#endif
        }
    };
    std::array<Tone,2> tone{};
    Colour pre{},post{};
    std::array<float,2> filterBass{};
    void oscillator(int oscillator,float& mid,float& side,float amount,int taps,bool hasWidth,const SignatureCoefficients& c) noexcept {
        if(amount<=0.f)return;
        // Conservative peak headroom for coherent stacks (up to 0.54 dB),
        // with no gain penalty for a single oscillator.
        const float headroom=1-.06f*amount*std::clamp((taps-1)*(1.f/15),0.f,1.f);
        tone[std::size_t(oscillator)].process(mid,side,amount,headroom,hasWidth,c);
    }
    void preFilter(float& mid,float& side,float amount,const SignatureCoefficients& c) noexcept {
        if(amount<=0.f)return;
        float l=mid+side,r=mid-side;pre.process(l,r,amount,c,false);
        mid=.5f*(l+r);side=.5f*(l-r);
    }
    void resonanceBody(float& mid,float& side,float amount,int mode,float resonance,float cutoff,const SignatureCoefficients& c) noexcept {
        if(amount<=0.f)return;
        // Only low-pass modes: never leak around a high-pass, notch,
        // comb or formant. Avoid boosting subsonic cutoff settings.
        if(mode!=0&&mode!=1&&mode!=4&&mode!=5){filterBass={};return;}
        filterBass[0]+=c.bass*(mid-filterBass[0]);filterBass[1]+=c.bass*(side-filterBass[1]);
        const float wet=amount*(mode==5?.075f:.125f)*std::clamp(resonance/.95f,0.f,1.f)*std::clamp((cutoff-60.f)/180.f,0.f,1.f);
        mid+=wet*filterBass[0];side+=wet*filterBass[1];
    }
    void postVca(float& l,float& r,float amount,const SignatureCoefficients& c) noexcept {
        if(amount<=0.f)return;
        // Operate in nominal voice-voltage units. Preserve the VCA itself
        // and the existing velocity, envelope, pan and master gain stages.
        post.process(l,r,amount,c,true);
    }
};
}
