#pragma once
#include "SignatureVoicing.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif
namespace infinity::postsoa {
// Independent state per physical note slot and channel, not per unison tap.
// Shared rate/control coefficients, no shared filter history or nonlinear mix.
constexpr int maxNotes=24;
struct Bank {
    alignas(32) std::array<double,2*maxNotes> bass{},mud{},air{},dcIn{},dcOut{};
    alignas(32) std::array<float,2*maxNotes> postDc{};
    double rate=0,low=0,mid=0,high=0,dc=0;
    void prepare(double sr) noexcept {
        if(rate==sr)return;
        rate=sr;low=-std::expm1(-2*3.141592653589793*110/sr);
        mid=-std::expm1(-2*3.141592653589793*430/sr);
        high=-std::expm1(-2*3.141592653589793*3900/sr);
        dc=std::exp(-2*3.141592653589793*8/sr);
    }
    void resetNote(int n) noexcept {
        for(int i=2*n;i<2*n+2;++i){
            bass[i]=mud[i]=air[i]=dcIn[i]=dcOut[i]=0.;
            postDc[i]=0.f;
        }
    }
};
struct Controls {
    double middle,brilliance;
    float wet;
    bool signature;
    Controls(float amount,float density) noexcept:
        middle(-.18+.46*amount+.36*density),brilliance(.085-.11*amount-.055*density),
        wet(amount*.14f),signature(amount>0.f){}
};
struct alignas(32) Frame {
    std::array<float,2*maxNotes> audio{};
    std::array<float,maxNotes> centreWeight{};
    std::uint32_t mask=0;
};
inline void scalarOne(Bank& s,int i,float& l,float& r,float centreWeight,bool circuit,
                      const Controls& a,const SignatureCoefficients& c) noexcept {
    const int k=2*i;
    if(circuit){
#if defined(__SSE2__) || defined(_M_X64)
        const auto x=_mm_setr_pd(double(l),double(r));
        const auto clean=_mm_add_pd(_mm_sub_pd(x,_mm_load_pd(s.dcIn.data()+k)),_mm_mul_pd(_mm_set1_pd(s.dc),_mm_load_pd(s.dcOut.data()+k)));
        _mm_store_pd(s.dcIn.data()+k,x);_mm_store_pd(s.dcOut.data()+k,clean);
        auto advance=[&](auto& state,double pole){
            const auto z=_mm_load_pd(state.data()+k),n=_mm_add_pd(z,_mm_mul_pd(_mm_set1_pd(pole),_mm_sub_pd(clean,z)));
            _mm_store_pd(state.data()+k,n);return n;
        };
        const auto bass=advance(s.bass,s.low),mud=advance(s.mud,s.mid),air=advance(s.air,s.high);
        auto signal=_mm_add_pd(clean,_mm_mul_pd(_mm_set1_pd(a.middle),_mm_sub_pd(mud,bass)));
        signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(a.brilliance),_mm_sub_pd(clean,air)));
        signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(.025),bass));
        const auto output=_mm_cvtpd_ps(signal);
        l=_mm_cvtss_f32(output);r=_mm_cvtss_f32(_mm_shuffle_ps(output,output,_MM_SHUFFLE(1,1,1,1)));
#else
        const auto run=[&](float x,int j){
            const double clean=x-s.dcIn[j]+s.dc*s.dcOut[j];s.dcIn[j]=x;s.dcOut[j]=clean;
            s.bass[j]+=s.low*(clean-s.bass[j]);s.mud[j]+=s.mid*(clean-s.mud[j]);s.air[j]+=s.high*(clean-s.air[j]);
            return float(clean+a.middle*(s.mud[j]-s.bass[j])+a.brilliance*(clean-s.air[j])+.025*s.bass[j]);
        };
        l=run(l,k);r=run(r,k+1);
#endif
        const float lowSide=float((s.bass[k]-s.bass[k+1])*(.175*centreWeight));
        l-=lowSide;r+=lowSide;
    }
    // Signature colour has its own switch; preserve circuit history when
    // bypassed, and signature history even if circuit voicing is disabled.
    if(a.signature){
#if defined(__SSE2__) || defined(_M_X64)
        const auto dry=_mm_setr_ps(l,r,0,0),x=_mm_mul_ps(dry,_mm_set1_ps(1.f/.14f));
        const auto t=_mm_max_ps(_mm_set1_ps(-4.f),_mm_min_ps(_mm_set1_ps(4.f),x)),sq=_mm_mul_ps(t,t);
        const auto delta=_mm_div_ps(_mm_mul_ps(sq,_mm_sub_ps(_mm_set1_ps(.016f),_mm_mul_ps(_mm_set1_ps(.040f),t))),
                                    _mm_add_ps(_mm_set1_ps(1.f),_mm_mul_ps(_mm_set1_ps(.45f),sq)));
        auto z=_mm_castsi128_ps(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(s.postDc.data()+k)));
        z=_mm_add_ps(z,_mm_mul_ps(_mm_set1_ps(c.dc),_mm_sub_ps(delta,z)));
        _mm_storel_epi64(reinterpret_cast<__m128i*>(s.postDc.data()+k),_mm_castps_si128(z));
        const auto y=_mm_add_ps(dry,_mm_mul_ps(_mm_set1_ps(a.wet),_mm_add_ps(_mm_sub_ps(delta,z),_mm_mul_ps(_mm_set1_ps(.012f),x))));
        l=_mm_cvtss_f32(y);r=_mm_cvtss_f32(_mm_shuffle_ps(y,y,_MM_SHUFFLE(1,1,1,1)));
#else
        const auto run=[&](float& dry,int j){
            const float x=dry*(1.f/.14f),t=std::clamp(x,-4.f,4.f),sq=t*t,delta=sq*(.016f-.040f*t)/(1.f+.45f*sq);
            s.postDc[j]+=c.dc*(delta-s.postDc[j]);dry+=a.wet*(delta-s.postDc[j]+.012f*x);
        };
        run(l,k);run(r,k+1);
#endif
    }
}
struct OwnedBank {
    alignas(32) std::array<double,2> bass{},mud{},air{},dcIn{},dcOut{};
    alignas(32) std::array<float,2> postDc{};
    double rate=0,low=0,mid=0,high=0,dc=0;
};
inline void scalarOwnedOne(OwnedBank& s,int i,float& l,float& r,float centreWeight,bool circuit,
                      const Controls& a,const SignatureCoefficients& c) noexcept {
    const int k=2*i;
    if(circuit){
#if defined(__SSE2__) || defined(_M_X64)
        const auto x=_mm_setr_pd(double(l),double(r));
        const auto clean=_mm_add_pd(_mm_sub_pd(x,_mm_load_pd(s.dcIn.data()+k)),_mm_mul_pd(_mm_set1_pd(s.dc),_mm_load_pd(s.dcOut.data()+k)));
        _mm_store_pd(s.dcIn.data()+k,x);_mm_store_pd(s.dcOut.data()+k,clean);
        auto advance=[&](auto& state,double pole){
            const auto z=_mm_load_pd(state.data()+k),n=_mm_add_pd(z,_mm_mul_pd(_mm_set1_pd(pole),_mm_sub_pd(clean,z)));
            _mm_store_pd(state.data()+k,n);return n;
        };
        const auto bass=advance(s.bass,s.low),mud=advance(s.mud,s.mid),air=advance(s.air,s.high);
        auto signal=_mm_add_pd(clean,_mm_mul_pd(_mm_set1_pd(a.middle),_mm_sub_pd(mud,bass)));
        signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(a.brilliance),_mm_sub_pd(clean,air)));
        signal=_mm_add_pd(signal,_mm_mul_pd(_mm_set1_pd(.025),bass));
        const auto output=_mm_cvtpd_ps(signal);
        l=_mm_cvtss_f32(output);r=_mm_cvtss_f32(_mm_shuffle_ps(output,output,_MM_SHUFFLE(1,1,1,1)));
#else
        const auto run=[&](float x,int j){
            const double clean=x-s.dcIn[j]+s.dc*s.dcOut[j];s.dcIn[j]=x;s.dcOut[j]=clean;
            s.bass[j]+=s.low*(clean-s.bass[j]);s.mud[j]+=s.mid*(clean-s.mud[j]);s.air[j]+=s.high*(clean-s.air[j]);
            return float(clean+a.middle*(s.mud[j]-s.bass[j])+a.brilliance*(clean-s.air[j])+.025*s.bass[j]);
        };
        l=run(l,k);r=run(r,k+1);
#endif
        const float lowSide=float((s.bass[k]-s.bass[k+1])*(.175*centreWeight));
        l-=lowSide;r+=lowSide;
    }
    // Signature colour has its own switch; preserve circuit history when
    // bypassed, and signature history even if circuit voicing is disabled.
    if(a.signature){
#if defined(__SSE2__) || defined(_M_X64)
        const auto dry=_mm_setr_ps(l,r,0,0),x=_mm_mul_ps(dry,_mm_set1_ps(1.f/.14f));
        const auto t=_mm_max_ps(_mm_set1_ps(-4.f),_mm_min_ps(_mm_set1_ps(4.f),x)),sq=_mm_mul_ps(t,t);
        const auto delta=_mm_div_ps(_mm_mul_ps(sq,_mm_sub_ps(_mm_set1_ps(.016f),_mm_mul_ps(_mm_set1_ps(.040f),t))),
                                    _mm_add_ps(_mm_set1_ps(1.f),_mm_mul_ps(_mm_set1_ps(.45f),sq)));
        auto z=_mm_castsi128_ps(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(s.postDc.data()+k)));
        z=_mm_add_ps(z,_mm_mul_ps(_mm_set1_ps(c.dc),_mm_sub_ps(delta,z)));
        _mm_storel_epi64(reinterpret_cast<__m128i*>(s.postDc.data()+k),_mm_castps_si128(z));
        const auto y=_mm_add_ps(dry,_mm_mul_ps(_mm_set1_ps(a.wet),_mm_add_ps(_mm_sub_ps(delta,z),_mm_mul_ps(_mm_set1_ps(.012f),x))));
        l=_mm_cvtss_f32(y);r=_mm_cvtss_f32(_mm_shuffle_ps(y,y,_MM_SHUFFLE(1,1,1,1)));
#else
        const auto run=[&](float& dry,int j){
            const float x=dry*(1.f/.14f),t=std::clamp(x,-4.f,4.f),sq=t*t,delta=sq*(.016f-.040f*t)/(1.f+.45f*sq);
            s.postDc[j]+=c.dc*(delta-s.postDc[j]);dry+=a.wet*(delta-s.postDc[j]+.012f*x);
        };
        run(l,k);run(r,k+1);
#endif
    }
}
#if defined(__x86_64__) || defined(_M_X64)
void vectorBank(Bank&,Frame&,const Controls&,const SignatureCoefficients&) noexcept;
#endif
}

