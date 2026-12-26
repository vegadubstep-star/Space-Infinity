#include "GinCutoffCohort0928.h"
#include <immintrin.h>
namespace infinity::gin0928::control {
namespace {
using D=__m256d;using F=__m256;
inline D d(double x){return _mm256_set1_pd(x);}
inline F f(float x){return _mm256_set1_ps(x);}
inline D add(D a,D b){return _mm256_add_pd(a,b);}
inline D sub(D a,D b){return _mm256_sub_pd(a,b);}
inline D mul(D a,D b){return _mm256_mul_pd(a,b);}
inline D div(D a,D b){return _mm256_div_pd(a,b);}
inline D expSmall4(D r) {
    auto p=d(1./362880.);
    p=add(mul(p,r),d(1./40320.));p=add(mul(p,r),d(1./5040.));p=add(mul(p,r),d(1./720.));p=add(mul(p,r),d(1./120.));
    p=add(mul(p,r),d(1./24.));p=add(mul(p,r),d(1./6.));p=add(mul(p,r),d(.5));p=add(mul(p,r),d(1));p=add(mul(p,r),d(1));
    return p;
}
void bounded8(const float* x,float* out){
    for(int i=0;i<8;i+=4){
        const auto v=_mm256_cvtps_pd(_mm_loadu_ps(x+i));
        // Match existing actual scalar nearest integer, ties away from zero.
        const auto bias=_mm256_blendv_pd(d(-.5),d(.5),_mm256_cmp_pd(v,d(0),_CMP_GE_OQ));
        const auto integers=_mm256_cvttpd_epi32(add(v,bias));
        const auto n=_mm256_cvtepi32_pd(integers);
        const auto r=mul(sub(v,n),d(.693147180559945309417232121458));
        const auto e=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(integers,_mm_set1_epi32(1023))),52);
        _mm_storeu_ps(out+i,_mm256_cvtpd_ps(mul(expSmall4(r),_mm256_castsi256_pd(e))));
        const auto mag=_mm256_andnot_pd(d(-0.),v);
        const auto bad=_mm256_movemask_pd(_mm256_cmp_pd(mag,d(8),_CMP_NLE_UQ));
        for(int j=0;j<4;++j)if(bad&(1<<j))out[i+j]=std::exp2(x[i+j]);
    }
}
}
void eight(Lane* lane,const Config& c,ExactExp2Cache* shared,Counts* count) noexcept {
    // Fail closed on unsupported context; scalar code uses the original
    // function and retains all nonfinite handling of the actual reference.
    if(c.mode<0||c.mode>4||!std::isfinite(c.sr)||!std::isfinite(c.smoothing)){
        for(int i=0;i<8;++i)scalar(lane[i],c,shared,count);return;}
    alignas(32) float exponent[8]{},ratio[8]{},base[8],smooth[8],target[8],computed[8]{};
    unsigned change=0,sharedMask=0;
    for(int i=0;i<8;++i){
        auto& l=lane[i];
        if(!std::isfinite(l.base)||!std::isfinite(l.octave)||!std::isfinite(l.target)||!std::isfinite(*l.smooth)){
            for(int j=0;j<8;++j)scalar(lane[j],c,shared,count);return;}
        base[i]=l.base;smooth[i]=*l.smooth;target[i]=l.target;
        if(l.sharedTarget){sharedMask|=1u<<i;ratio[i]=1;continue;}
        if(l.octave==0.f)ratio[i]=1;
        else if(l.octave==l.cache->exponent)ratio[i]=l.cache->ratio;
        else {change|=1u<<i;exponent[i]=l.octave;}
    }
    if(c.bounded&&change)bounded8(exponent,computed);
    // Original cache semantics, including the shared most-recent key.
    // Exactly ascending lanes, with a zero exponent not clearing the cache.
    for(int i=0;i<8;++i)if(change&(1u<<i)){
        auto& l=lane[i];auto& k=*l.cache;
        if(!c.bounded){if(count)++count->exact;ratio[i]=shared?k.getShared(l.octave,*shared):k.get(l.octave);}
        else{
            if(shared){
                if(shared->exponent!=l.octave){shared->exponent=l.octave;shared->ratio=computed[i];if(count)++count->approx;}
                k.ratio=shared->ratio;
            }else {k.ratio=computed[i];if(count)++count->approx;}
            k.exponent=l.octave;ratio[i]=k.ratio;
        }
    }
    auto t=_mm256_max_ps(f(20),_mm256_min_ps(f(float(c.sr*.4)),_mm256_mul_ps(_mm256_load_ps(base),_mm256_load_ps(ratio))));
    if(sharedMask){
        alignas(32) int mask[8];for(int i=0;i<8;++i)mask[i]=(sharedMask&(1u<<i))?-1:0;
        t=_mm256_blendv_ps(t,_mm256_load_ps(target),_mm256_castsi256_ps(_mm256_load_si256(reinterpret_cast<const __m256i*>(mask))));
    }
    const auto old=_mm256_load_ps(smooth);
    const auto next=_mm256_blendv_ps(_mm256_add_ps(old,_mm256_mul_ps(f(c.smoothing),_mm256_sub_ps(t,old))),t,_mm256_cmp_ps(old,f(0),_CMP_LE_OQ));
    _mm256_store_ps(smooth,next);
    unsigned continuous=0;
    alignas(32) double delta[8]{},anchor[8]{};
    for(int i=0;i<8;++i){
        *lane[i].smooth=smooth[i];auto& fc=*lane[i].coeff;
        const bool same=c.sr==fc.previousRate&&c.mode==fc.previousMode&&fc.previousStereo&&fc.previousContinuous;
        if(same&&smooth[i]==fc.previousFrequency){if(count)++count->held;continue;}
        const auto x=(double(smooth[i])-fc.anchorFrequency)*fc.anglePerHz;
        if(!same||std::abs(x)>.002){fc.update(smooth[i],c.sr,c.mode,true,true);if(count)++count->anchors;continue;}
        delta[i]=x;anchor[i]=c.mode==0?fc.anchorOnePole:fc.anchorG;continuous|=1u<<i;
    }
    if(continuous){
        alignas(32) double result[8];
        for(int i=0;i<8;i+=4){
            const auto x=_mm256_load_pd(delta+i),a=_mm256_load_pd(anchor+i);D y;
            if(c.mode==0){
                const auto h=mul(d(-2),x);
                // Original expm1Small and anchor update, same operation order.
                const auto em=mul(h,add(d(1),mul(h,add(d(.5),mul(h,add(d(1./6.),div(h,d(24.))))))));
                y=sub(a,mul(sub(d(1),a),em));
            }else{
                const auto x2=mul(x,x);const auto tan=mul(x,add(d(1),mul(x2,add(d(1./3.),mul(x2,d(2./15.))))));
                y=div(add(a,tan),sub(d(1),mul(a,tan)));
            }
            _mm256_store_pd(result+i,y);
        }
        for(int i=0;i<8;++i)if(continuous&(1u<<i)){
            auto& fc=*lane[i].coeff;fc.previousFrequency=smooth[i];
            fc.g=c.mode==0?0.:result[i];fc.onePole=c.mode==0?float(result[i]):0.f;fc.acidG=0.;
            if(count)++count->continuous;
        }
    }
    if(count)++count->group;
}
}
