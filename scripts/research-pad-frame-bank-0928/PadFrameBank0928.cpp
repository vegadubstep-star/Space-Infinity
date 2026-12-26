#include "PadFrameBank0928.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <cmath>
#include "FloatTanh.h"
namespace padframe0928 {
#if !defined(_MSC_VER)
#define PFI inline __attribute__((target("avx2"),always_inline))
#define PFN __attribute__((target("avx2"),noinline))
#else
#define PFI __forceinline
#define PFN __declspec(noinline)
#endif
using M=__m256;
PFI M s(float x){return _mm256_set1_ps(x);}
PFI M a(M x,M y){return _mm256_add_ps(x,y);}
PFI M d(M x,M y){return _mm256_sub_ps(x,y);}
PFI M m(M x,M y){return _mm256_mul_ps(x,y);}
PFI M pre(M x,M sig,float coeff,float* state) {
    auto t=_mm256_max_ps(s(-4.f),_mm256_min_ps(s(4.f),x)),sq=m(t,t);
    auto delta=_mm256_div_ps(m(sq,d(s(.035f),m(s(.095f),t))),a(s(1),m(s(.45f),sq)));
    auto z=_mm256_load_ps(state);z=a(z,m(s(coeff),d(delta,z)));_mm256_store_ps(state,z);
    return a(x,m(sig,a(d(delta,z),m(s(.028f),x))));
}
PFI M drive(M x,const infinity::MusicalDrive& q){
    if(!q.amount)return x;
    alignas(32) float y[8];_mm256_store_ps(y,m(x,s(q.gain)));
    for(auto& v:y)v=std::tanh(v);
    return a(x,m(s(q.wet),d(m(_mm256_load_ps(y),s(q.normalisation)),x)));
}
PFI __m128 svf(__m128 x,double* z0,double* z1,__m256d g,__m256d inv,__m256d damping,int response){
    auto a=_mm256_load_pd(z0),b=_mm256_load_pd(z1);
    auto band=_mm256_mul_pd(_mm256_add_pd(a,_mm256_mul_pd(g,_mm256_sub_pd(_mm256_cvtps_pd(x),b))),inv);
    auto low=_mm256_add_pd(b,_mm256_mul_pd(g,band));
    _mm256_store_pd(z0,_mm256_sub_pd(_mm256_add_pd(band,band),a));
    _mm256_store_pd(z1,_mm256_sub_pd(_mm256_add_pd(low,low),b));
    return _mm256_cvtpd_ps(response==0?low:response==1?_mm256_sub_pd(_mm256_sub_pd(_mm256_cvtps_pd(x),_mm256_mul_pd(damping,band)),low):band);
}
PFN void runEight(Bank& b,Packet* packets,size_t j,int mode,const infinity::SignatureCoefficients& c,const infinity::MusicalDrive& driveControl,const Warmth& warmth,bool doDrive) noexcept {
    alignas(32) float raw[8],side[8],sig[8],pole[8],res[8],fm[8],fs[8];
    alignas(32) double g[8],inv[8],inv2[8],damp[8];
    for(size_t i=0;i<8;++i){
        const auto& p=packets[j+i];raw[i]=p.raw;side[i]=p.rawSide;sig[i]=p.voiceSignature;
        pole[i]=p.voiceOnePole;res[i]=p.voiceRes;g[i]=p.filterG;inv[i]=p.inv;inv2[i]=p.inv2;damp[i]=p.damping;
    }
    auto mm=_mm256_load_ps(raw),ss=_mm256_load_ps(side),sg=_mm256_load_ps(sig);
    auto l=pre(a(mm,ss),sg,c.dc,b.pre[0]+j),r=pre(d(mm,ss),sg,c.dc,b.pre[1]+j);
    mm=m(s(.5f),a(l,r));ss=m(s(.5f),d(l,r));
    if(warmth.amount>0.f){
        alignas(32) float L[8],R[8];
        _mm256_store_ps(L,a(m(a(mm,ss),s(warmth.drive)),s(warmth.bias)));
        _mm256_store_ps(R,a(m(d(mm,ss),s(warmth.drive)),s(warmth.bias)));
        for(size_t k=0;k<8;++k){L[k]=infinity::floatTanh(L[k]);R[k]=infinity::floatTanh(R[k]);}
        l=m(d(_mm256_load_ps(L),s(warmth.centre)),s(warmth.scale));
        r=m(d(_mm256_load_ps(R),s(warmth.centre)),s(warmth.scale));
        mm=a(mm,m(s(warmth.amount),d(m(a(l,r),s(.5f)),mm)));
        ss=a(ss,m(s(warmth.amount),d(m(d(l,r),s(.5f)),ss)));
    }
    if(doDrive){
        l=drive(a(mm,ss),driveControl);r=drive(d(mm,ss),driveControl);
        mm=m(s(.5f),a(l,r));ss=m(s(.5f),d(l,r));
    }
    _mm256_store_ps(raw,mm);_mm256_store_ps(side,ss);
    if(mode==0){
        auto q=_mm256_load_ps(pole),rr=a(s(1),m(_mm256_load_ps(res),s(.7f)));
        auto y=_mm256_load_ps(b.pole[0]+j);
        y=a(y,m(q,d(m(mm,rr),y)));_mm256_store_ps(b.pole[0]+j,y);_mm256_store_ps(fm,y);
        y=_mm256_load_ps(b.pole[1]+j);
        y=a(y,m(q,d(m(ss,rr),y)));_mm256_store_ps(b.pole[1]+j,y);_mm256_store_ps(fs,y);
    }else{
        for(size_t i=0;i<8;i+=4)for(int ch=0;ch<2;++ch){
            const auto gg=_mm256_load_pd(g+i),ii=_mm256_load_pd(inv+i),ii2=_mm256_load_pd(inv2+i);
            auto y=svf(_mm_load_ps((ch?side:raw)+i),b.z[ch][0]+j+i,b.z[ch][1]+j+i,gg,ii,_mm256_load_pd(damp+i),mode==4?0:mode-1);
            if(mode==4)y=svf(y,b.cascade[ch][0]+j+i,b.cascade[ch][1]+j+i,gg,ii2,_mm256_set1_pd(1.4142),0);
            _mm_store_ps((ch?fs:fm)+i,y);
        }
    }
    for(size_t i=0;i<8;++i){
        auto& p=packets[j+i];p.raw=raw[i];p.rawSide=side[i];p.filtered=fm[i];p.filteredSide=fs[i];
    }
}
#undef PFI
#undef PFN
}
#endif
