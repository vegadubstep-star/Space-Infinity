#include "GinResidentCutoff0928.h"
#include <immintrin.h>
namespace infinity::gin0928::control {
void Resident::acquire(int i,const Lane& l)noexcept{
    const auto& q=*l.coeff;exponent[i]=l.cache->exponent;ratio[i]=l.cache->ratio;smooth[i]=*l.smooth;
    previousFrequency[i]=q.previousFrequency;onePole[i]=q.onePole;anchorFrequency[i]=q.anchorFrequency;
    anchorG[i]=q.anchorG;anchorPole[i]=q.anchorOnePole;anchorAcid[i]=q.anchorAcidG;anglePerHz[i]=q.anglePerHz;
    g[i]=q.g;acid[i]=q.acidG;previousRate[i]=q.previousRate;previousMode[i]=q.previousMode;
    previousStereo[i]=q.previousStereo;previousContinuous[i]=q.previousContinuous;
}
void Resident::release(int i,Lane& l)const noexcept{
    auto& q=*l.coeff;l.cache->exponent=exponent[i];l.cache->ratio=ratio[i];*l.smooth=smooth[i];
    q.previousFrequency=previousFrequency[i];q.onePole=onePole[i];q.anchorFrequency=anchorFrequency[i];
    q.anchorG=anchorG[i];q.anchorOnePole=anchorPole[i];q.anchorAcidG=anchorAcid[i];q.anglePerHz=anglePerHz[i];
    q.g=g[i];q.acidG=acid[i];q.previousRate=previousRate[i];q.previousMode=previousMode[i];
    q.previousStereo=previousStereo[i];q.previousContinuous=previousContinuous[i];
}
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
        const auto bias=_mm256_blendv_pd(d(-.5),d(.5),_mm256_cmp_pd(v,d(0),_CMP_GE_OQ));
        const auto integers=_mm256_cvttpd_epi32(add(v,bias));const auto n=_mm256_cvtepi32_pd(integers);
        const auto r=mul(sub(v,n),d(.693147180559945309417232121458));
        const auto e=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(integers,_mm_set1_epi32(1023))),52);
        _mm_storeu_ps(out+i,_mm256_cvtpd_ps(mul(expSmall4(r),_mm256_castsi256_pd(e))));
        const auto bad=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(d(-0.),v),d(8),_CMP_NLE_UQ));
        for(int j=0;j<4;++j)if(bad&(1<<j))out[i+j]=std::exp2(x[i+j]);
    }
}
inline __m256i laneMask(unsigned b){return _mm256_setr_epi32(-(int(b)&1),-((int(b)>>1)&1),-((int(b)>>2)&1),-((int(b)>>3)&1),-((int(b)>>4)&1),-((int(b)>>5)&1),-((int(b)>>6)&1),-((int(b)>>7)&1));}
}
void Resident::advance(const float* base,const float* oct,const float* sharedTarget,unsigned sharedMask,
                       const Config& c,ExactExp2Cache* shared,Counts* count)noexcept{
    const auto input=_mm256_loadu_ps(oct);
    const auto zeroMask=_mm256_cmp_ps(input,f(0),_CMP_EQ_OQ);
    const unsigned changed=unsigned(_mm256_movemask_ps(_mm256_andnot_ps(zeroMask,_mm256_cmp_ps(input,_mm256_load_ps(exponent),_CMP_NEQ_UQ))))&~sharedMask;
    if(changed){
        alignas(32) float eval[8];
        if(c.bounded)bounded8(oct,eval);
        for(int j=0;j<8;++j)if(changed&(1u<<j)){
            if(shared){
                if(shared->exponent!=oct[j]){shared->exponent=oct[j];shared->ratio=c.bounded?eval[j]:std::exp2(oct[j]);}
                ratio[j]=shared->ratio;
            }else ratio[j]=c.bounded?eval[j]:std::exp2(oct[j]);
            exponent[j]=oct[j];if(count){if(c.bounded)++count->approx;else ++count->exact;}
        }
    }
    const auto r=_mm256_blendv_ps(_mm256_load_ps(ratio),f(1),zeroMask);
    auto t=_mm256_max_ps(f(20),_mm256_min_ps(f(float(c.sr*.4)),_mm256_mul_ps(_mm256_loadu_ps(base),r)));
    if(sharedMask)t=_mm256_blendv_ps(t,_mm256_loadu_ps(sharedTarget),_mm256_castsi256_ps(laneMask(sharedMask)));
    const auto old=_mm256_load_ps(smooth);
    const auto next=_mm256_blendv_ps(_mm256_add_ps(old,_mm256_mul_ps(f(c.smoothing),_mm256_sub_ps(t,old))),t,_mm256_cmp_ps(old,f(0),_CMP_LE_OQ));
    _mm256_store_ps(smooth,next);
    const unsigned freqChanged=unsigned(_mm256_movemask_ps(_mm256_cmp_ps(next,_mm256_load_ps(previousFrequency),_CMP_NEQ_UQ)));
    unsigned need=0;
    for(int j=0;j<8;++j)if(c.sr!=previousRate[j]||c.mode!=previousMode[j]||!previousStereo[j]||!previousContinuous[j])need|=1u<<j;
    if(!(freqChanged|need)){if(count){count->held+=8;++count->group;}return;}
    unsigned continuous=0,anchors=need;
    alignas(32) double delta[8];
    for(int j=0;j<8;j+=4){
        const auto sm=_mm256_cvtps_pd(_mm_load_ps(smooth+j));
        const auto x=mul(sub(sm,_mm256_load_pd(anchorFrequency+j)),_mm256_load_pd(anglePerHz+j));
        _mm256_store_pd(delta+j,x);
        anchors|=unsigned(_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(d(-0.),x),d(.002),_CMP_GT_OQ)))<<j;
    }
    anchors&=(freqChanged|need);
    continuous=freqChanged&~anchors;
    if(continuous){
        for(int j=0;j<8;j+=4){
            const auto mask=_mm256_castsi256_pd(_mm256_cvtepi32_epi64(_mm256_castsi256_si128(laneMask(continuous>>j))));
            const auto x=_mm256_load_pd(delta+j);
            if(c.mode==0){
                const auto a=_mm256_load_pd(anchorPole+j),h=mul(d(-2),x);
                const auto em=mul(h,add(d(1),mul(h,add(d(.5),mul(h,add(d(1./6.),div(h,d(24.))))))));
                const auto result=sub(a,mul(sub(d(1),a),em));
                const auto m=_mm_castsi128_ps(_mm256_castsi256_si128(laneMask(continuous>>j)));
                _mm_store_ps(onePole+j,_mm_blendv_ps(_mm_load_ps(onePole+j),_mm256_cvtpd_ps(result),m));
                _mm256_store_pd(g+j,_mm256_blendv_pd(_mm256_load_pd(g+j),d(0),mask));
            }else{
                const auto a=_mm256_load_pd(anchorG+j);
                const auto x2=mul(x,x);const auto tan=mul(x,add(d(1),mul(x2,add(d(1./3.),mul(x2,d(2./15.))))));
                const auto result=div(add(a,tan),sub(d(1),mul(a,tan)));
                _mm256_store_pd(g+j,_mm256_blendv_pd(_mm256_load_pd(g+j),result,mask));
                const auto m=_mm_castsi128_ps(_mm256_castsi256_si128(laneMask(continuous>>j)));
                _mm_store_ps(onePole+j,_mm_blendv_ps(_mm_load_ps(onePole+j),_mm_setzero_ps(),m));
            }
            _mm256_store_pd(acid+j,_mm256_blendv_pd(_mm256_load_pd(acid+j),d(0),mask));
        }
        _mm256_store_ps(previousFrequency,_mm256_blendv_ps(_mm256_load_ps(previousFrequency),next,_mm256_castsi256_ps(laneMask(continuous))));
    }
    for(int j=0;j<8;++j)if(anchors&(1u<<j)){
        ExactExp2Cache cache;VoiceFilterCoefficients coeff;float value;
        Lane l{&cache,&coeff,&value};
        release(j,l);coeff.update(value,c.sr,c.mode,true,true);acquire(j,l);
    }
    if(count){++count->group;for(int j=0;j<8;++j){if(anchors&(1u<<j))++count->anchors;else if(continuous&(1u<<j))++count->continuous;else ++count->held;}}
}
}
