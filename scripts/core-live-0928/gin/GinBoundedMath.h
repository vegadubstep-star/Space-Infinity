#pragma once
// Research only: a deterministic bounded approximation. Original libm is the
// default and remains the reference; no DSP sample or control age is skipped.
// Immutable table created before audio processing; no function-local init.
#include <array>
#include <cmath>
#include <immintrin.h>
#include <algorithm>
namespace ginmath {
inline thread_local bool useBounded=false;
inline constexpr int size=16384;
struct Table {
    std::array<float,size+1> tanh{};
    Table(){for(int i=0;i<=size;++i)tanh[i]=float(std::tanh(double(i)/4096.));}
};
inline const Table table{};
struct Scope {bool old;explicit Scope(bool v) noexcept:old(useBounded){useBounded=v;}~Scope(){useBounded=old;}};
inline double sinPoly(double x) noexcept {
    constexpr double pi=3.14159265358979323846;
    if(x<0||x>2*pi||!std::isfinite(x))return std::sin(x);
    double y=x>pi?x-2*pi:x;
    if(y>pi*.5)y=pi-y;
    if(y<-pi*.5)y=-pi-y;
    const double z=y*y;
    double p=-1./1307674368000.;
    p=p*z+1./6227020800.;p=p*z-1./39916800.;p=p*z+1./362880.;
    p=p*z-1./5040.;p=p*z+1./120.;p=p*z-1./6.;
    return y+(y*z)*p;
}
inline double expSmall(double r) noexcept {
    double p=1./362880.;
    p=p*r+1./40320.;p=p*r+1./5040.;p=p*r+1./720.;p=p*r+1./120.;
    p=p*r+1./24.;p=p*r+1./6.;p=p*r+.5;p=p*r+1.;p=p*r+1.;
    return p;
}
inline double pitchExp(double x) noexcept {
    return std::abs(x)<=1./12.?expSmall(x*.693147180559945309417232121458):std::exp2(x);
}
inline float exp2f(float x) noexcept {
    if(!std::isfinite(x)||std::abs(x)>8)return std::exp2(x);
    // Rounding to nearest, ties to even, identical to vector path.
    const double n=std::nearbyint(double(x)),r=(double(x)-n)*.693147180559945309417232121458;
    return float(std::ldexp(expSmall(r),int(n)));
}
inline float tanhApprox(float x) noexcept {
    if(!std::isfinite(x)||std::abs(x)>4)return std::tanh(x);
    const float at=std::abs(x)*4096.f;
    const int i=std::min(int(at),size-1);
    const float f=at-float(i);
    const float y=table.tanh[i]+(table.tanh[i+1]-table.tanh[i])*f;
    return std::copysign(y,x);
}
inline __m256 tanh8(__m256 x) noexcept {
    const auto sign=_mm256_set1_ps(-0.f),mass=_mm256_andnot_ps(sign,x);
    const auto at=_mm256_mul_ps(_mm256_min_ps(mass,_mm256_set1_ps(4)),_mm256_set1_ps(4096));
    const auto i=_mm256_min_epi32(_mm256_cvttps_epi32(at),_mm256_set1_epi32(size-1));
    const auto f=_mm256_sub_ps(at,_mm256_cvtepi32_ps(i));
    const auto a=_mm256_i32gather_ps(table.tanh.data(),i,4);
    const auto b=_mm256_i32gather_ps(table.tanh.data(),_mm256_add_epi32(i,_mm256_set1_epi32(1)),4);
    auto y=_mm256_or_ps(_mm256_add_ps(a,_mm256_mul_ps(_mm256_sub_ps(b,a),f)),_mm256_and_ps(sign,x));
    const int outside=_mm256_movemask_ps(_mm256_cmp_ps(mass,_mm256_set1_ps(4),_CMP_NLE_UQ));
    if(outside){alignas(32) float in[8],out[8];_mm256_store_ps(in,x);_mm256_store_ps(out,y);for(int j=0;j<8;++j)if(outside&(1<<j))out[j]=std::tanh(in[j]);y=_mm256_load_ps(out);}
    return y;
}
using D=__m256d;
inline D d(double x){return _mm256_set1_pd(x);}
inline D add(D a,D b){return _mm256_add_pd(a,b);}
inline D sub(D a,D b){return _mm256_sub_pd(a,b);}
inline D mul(D a,D b){return _mm256_mul_pd(a,b);}
inline D sin4(D x) noexcept {
    constexpr double pi=3.14159265358979323846;
    auto y=_mm256_blendv_pd(x,sub(x,d(2*pi)),_mm256_cmp_pd(x,d(pi),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,sub(d(pi),y),_mm256_cmp_pd(y,d(pi*.5),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,sub(d(-pi),y),_mm256_cmp_pd(y,d(-pi*.5),_CMP_LT_OQ));
    auto z=mul(y,y);
    auto p=d(-1./1307674368000.);
    p=add(mul(p,z),d(1./6227020800.));p=add(mul(p,z),d(-1./39916800.));p=add(mul(p,z),d(1./362880.));
    p=add(mul(p,z),d(-1./5040.));p=add(mul(p,z),d(1./120.));p=add(mul(p,z),d(-1./6.));
    return add(y,mul(mul(y,z),p));
}
inline D expSmall4(D r) noexcept {
    auto p=d(1./362880.);
    p=add(mul(p,r),d(1./40320.));p=add(mul(p,r),d(1./5040.));p=add(mul(p,r),d(1./720.));p=add(mul(p,r),d(1./120.));
    p=add(mul(p,r),d(1./24.));p=add(mul(p,r),d(1./6.));p=add(mul(p,r),d(.5));p=add(mul(p,r),d(1));p=add(mul(p,r),d(1));
    return p;
}
inline void pitchRates(const float* lfo,float amount,const double* freq,const double* base,double sr,double* out) noexcept {
    for(int j=0;j<8;j+=4){
        const auto semi=_mm256_cvtps_pd(_mm_mul_ps(_mm_loadu_ps(lfo+j),_mm_set1_ps(amount)));
        const auto exp=expSmall4(mul(_mm256_div_pd(semi,d(12.)),d(.693147180559945309417232121458)));
        const auto result=_mm256_div_pd(mul(_mm256_loadu_pd(freq+j),exp),d(sr));
        _mm256_storeu_pd(out+j,_mm256_blendv_pd(result,_mm256_loadu_pd(base+j),_mm256_cmp_pd(semi,d(0),_CMP_EQ_OQ)));
    }
}
inline unsigned sine8(const double* x,float* out,double scale=1.) noexcept {
    unsigned fallback=0;
    for(int i=0;i<8;i+=4){
        auto v=_mm256_loadu_pd(x+i);
        auto f=_mm256_cvtpd_ps(mul(sin4(v),d(scale)));_mm_storeu_ps(out+i,f);
        int mask=_mm256_movemask_pd(_mm256_or_pd(_mm256_cmp_pd(v,d(0),_CMP_NGE_UQ),_mm256_cmp_pd(v,d(6.2831853071795864769),_CMP_NLE_UQ)));
        for(int j=0;j<4;++j)if(mask&(1<<j)){out[i+j]=float(scale*std::sin(x[i+j]));++fallback;}
    }return fallback;
}
inline unsigned exp2eight(const float* x,float* out) noexcept {
    unsigned fallback=0;
    for(int i=0;i<8;i+=4){
        auto v=_mm256_cvtps_pd(_mm_loadu_ps(x+i));
        // Match scalar nearbyint under default FE_TONEAREST, checked by test.
        auto n=_mm256_round_pd(v,_MM_FROUND_TO_NEAREST_INT|_MM_FROUND_NO_EXC);
        auto r=mul(sub(v,n),d(.693147180559945309417232121458));
        auto p=expSmall4(r);
        auto exponent=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(_mm256_cvttpd_epi32(n),_mm_set1_epi32(1023))),52);
        _mm_storeu_ps(out+i,_mm256_cvtpd_ps(mul(p,_mm256_castsi256_pd(exponent))));
        const auto abs=_mm256_andnot_pd(d(-0.),v);
        const int mask=_mm256_movemask_pd(_mm256_cmp_pd(abs,d(8),_CMP_NLE_UQ));
        for(int j=0;j<4;++j)if(mask&(1<<j)){out[i+j]=std::exp2(x[i+j]);++fallback;}
    }return fallback;
}
}
