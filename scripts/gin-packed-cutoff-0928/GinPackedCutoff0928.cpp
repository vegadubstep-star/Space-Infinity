#include "GinPackedCutoff0928.h"
#include "GinActualMath0928.h"
#include <immintrin.h>
#include <algorithm>
namespace infinity::gin0928::cutoff {
Result scalar(const Inputs& c,const Lane& l) noexcept {
    float e=(c.soundLife==0.f?0.f:c.soundLife*.07f*float(math::sine(l.lifePhase+l.calibration*3)+l.calibration))+l.motion*2+c.filterAmount*l.filterEnvelope+(l.velocity-c.velocityCentre)*c.filterVelocity+(c.upgraded?l.calibration*c.character*.09f:0)+l.calibration*c.spread*c.spreadScale;
    if(c.keyTrack>0)e+=l.keyOctaves;
    const float f=std::clamp(c.fc*math::exp2(e),20.f,c.upper);
    return {e,f,l.smooth<=0.f?f:l.smooth+c.smoothing*(f-l.smooth)};
}
using D=__m256d;using F=__m256;
inline D d(double x){return _mm256_set1_pd(x);}
inline F f(float x){return _mm256_set1_ps(x);}
inline D ad(D a,D b){return _mm256_add_pd(a,b);}
inline D su(D a,D b){return _mm256_sub_pd(a,b);}
inline D mu(D a,D b){return _mm256_mul_pd(a,b);}
inline F ad(F a,F b){return _mm256_add_ps(a,b);}
inline F su(F a,F b){return _mm256_sub_ps(a,b);}
inline F mu(F a,F b){return _mm256_mul_ps(a,b);}
inline D sin4(D x) {
    constexpr double p=3.1415926535897932384626433832795;
    auto wrap=[&](D a){a=_mm256_blendv_pd(a,su(a,d(2*p)),_mm256_cmp_pd(a,d(p),_CMP_GT_OQ));return _mm256_blendv_pd(a,ad(a,d(2*p)),_mm256_cmp_pd(a,d(-p),_CMP_LT_OQ));};
    auto y=wrap(wrap(x));
    y=_mm256_blendv_pd(y,su(d(p),y),_mm256_cmp_pd(y,d(p*.5),_CMP_GT_OQ));
    y=_mm256_blendv_pd(y,su(d(-p),y),_mm256_cmp_pd(y,d(-p*.5),_CMP_LT_OQ));
    auto z=mu(y,y);
    auto c=d(-1./1307674368000.);
    c=ad(mu(c,z),d(1./6227020800.));c=ad(mu(c,z),d(-1./39916800.));c=ad(mu(c,z),d(1./362880.));
    c=ad(mu(c,z),d(-1./5040.));c=ad(mu(c,z),d(1./120.));c=ad(mu(c,z),d(-1./6.));
    return ad(y,mu(mu(y,z),c));
}
inline __m128 exp4(__m128 x) {
    auto v=_mm256_cvtps_pd(x);
    auto adj=_mm256_blendv_pd(d(.5),d(-.5),_mm256_cmp_pd(v,d(0),_CMP_LT_OQ));
    auto nInt=_mm256_cvttpd_epi32(ad(v,adj));
    auto n=_mm256_cvtepi32_pd(nInt);
    auto r=mu(su(v,n),d(.693147180559945309417232121458));
    auto p=d(1./362880.);
    p=ad(mu(p,r),d(1./40320.));p=ad(mu(p,r),d(1./5040.));p=ad(mu(p,r),d(1./720.));
    p=ad(mu(p,r),d(1./120.));p=ad(mu(p,r),d(1./24.));p=ad(mu(p,r),d(1./6.));
    p=ad(mu(p,r),d(.5));p=ad(mu(p,r),d(1));p=ad(mu(p,r),d(1));
    auto bits=_mm256_slli_epi64(_mm256_cvtepi32_epi64(_mm_add_epi32(nInt,_mm_set1_epi32(1023))),52);
    auto e=_mm256_cvtpd_ps(mu(p,_mm256_castsi256_pd(bits)));
    int mask=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(d(-0.),v),d(8),_CMP_NLE_UQ));
    if(mask){float in[4],out[4];_mm_storeu_ps(in,x);_mm_storeu_ps(out,e);for(int i=0;i<4;i++)if(mask&(1<<i))out[i]=std::exp2(in[i]);e=_mm_loadu_ps(out);}
    return e;
}
void eight(const Inputs& c,const Lane* ls,Result* out) noexcept {
    alignas(32) double angle[8];
    alignas(32) float cal[8],motion[8],env[8],vel[8],key[8],old[8],life[8];
    for(int i=0;i<8;i++){cal[i]=ls[i].calibration;angle[i]=ls[i].lifePhase+cal[i]*3;motion[i]=ls[i].motion;env[i]=ls[i].filterEnvelope;vel[i]=ls[i].velocity;key[i]=ls[i].keyOctaves;old[i]=ls[i].smooth;}
    if(c.soundLife==0.f)for(auto& x:life)x=0.f;
    else for(int i=0;i<8;i+=4){
        auto a=_mm256_load_pd(angle+i);
        auto v=ad(sin4(a),_mm256_cvtps_pd(_mm_load_ps(cal+i)));
        auto result=_mm256_cvtpd_ps(v);_mm_store_ps(life+i,result);
        int mask=_mm256_movemask_pd(_mm256_cmp_pd(_mm256_andnot_pd(d(-0.),a),d(12.56637061435917295385),_CMP_NLE_UQ));
        if(mask)for(int j=0;j<4;j++)if(mask&(1<<j))life[i+j]=float(std::sin(angle[i+j])+cal[i+j]);
    }
    auto cv=_mm256_load_ps(cal);
    auto e=ad(mu(f(c.soundLife*.07f),_mm256_load_ps(life)),mu(_mm256_load_ps(motion),f(2)));
    e=ad(e,mu(f(c.filterAmount),_mm256_load_ps(env)));
    e=ad(e,mu(su(_mm256_load_ps(vel),f(c.velocityCentre)),f(c.filterVelocity)));
    e=ad(e,c.upgraded?mu(mu(cv,f(c.character)),f(.09f)):f(0));
    e=ad(e,mu(mu(cv,f(c.spread)),f(c.spreadScale)));
    if(c.keyTrack>0)e=ad(e,_mm256_load_ps(key));
    F r=_mm256_insertf128_ps(_mm256_castps128_ps256(exp4(_mm256_castps256_ps128(e))),exp4(_mm256_extractf128_ps(e,1)),1);
    auto t=_mm256_max_ps(f(20),_mm256_min_ps(f(c.upper),mu(f(c.fc),r)));
    auto o=_mm256_load_ps(old);
    auto sm=_mm256_blendv_ps(ad(o,mu(f(c.smoothing),su(t,o))),t,_mm256_cmp_ps(o,f(0),_CMP_LE_OQ));
    alignas(32) float ex[8],target[8],smooth[8];_mm256_store_ps(ex,e);_mm256_store_ps(target,t);_mm256_store_ps(smooth,sm);
    for(int i=0;i<8;i++)out[i]={ex[i],target[i],smooth[i]};
}
}
