#include "VectorWarp16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace infinity {
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 warpTableConcatPs(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256i warpTableConcatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 warpTableInterpolation(const float* ptr,__m256i x,__m256i y,__m256 frac) noexcept {
    // Each original table contains adjacent floats. For all non-wrap lanes
    // read the pair with one 64-bit gather (4 lanes x2); no new data, no
    // interpolation approximation. Wrapped pairs use original safe gathers.
    if(_mm256_movemask_epi8(_mm256_cmpeq_epi32(_mm256_and_si256(x,_mm256_set1_epi32(511)),_mm256_set1_epi32(511)))) {
        const auto a=_mm256_i32gather_ps(ptr,x,4),b=_mm256_i32gather_ps(ptr,y,4);
        return _mm256_add_ps(a,_mm256_mul_ps(frac,_mm256_sub_ps(b,a)));
    }
    const auto a=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_castsi256_si128(x),4);
    const auto b=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_extracti128_si256(x,1),4);
    const auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto first=_mm256_permute2f128_ps(lo,hi,0x20),second=_mm256_permute2f128_ps(lo,hi,0x31);
    return _mm256_add_ps(first,_mm256_mul_ps(frac,_mm256_sub_ps(second,first)));
}

#if defined(__clang__)
#pragma clang fp contract(off)
#endif
#if !defined(_MSC_VER)
#define WARPFN __attribute__((target("avx2"),noinline))
#else
#define WARPFN __declspec(noinline)
#endif
#if !defined(_MSC_VER)
#define WARPI __attribute__((target("avx2"),always_inline)) inline
#else
#define WARPI __forceinline
#endif
// Exact per-lane libm reference, no approximation needed. Most low-rate
// lanes use mip zero without invoking log2; high-rate lanes retain full LOD.
WARPI __m128 referenceLod4(__m256d q) noexcept {
    auto rate=_mm256_mul_pd(q,_mm256_set1_pd(1024.));
    if(_mm256_movemask_pd(_mm256_cmp_pd(rate,_mm256_set1_pd(1.),_CMP_LE_OQ))==15)return _mm_setzero_ps();
    alignas(32) double x[4];_mm256_store_pd(x,rate);
    alignas(16) float y[4];
    for(int j=0;j<4;++j)y[j]=x[j]<=1.?0.f:x[j]>=256.?8.f:float(std::log2(x[j]));
    return _mm_load_ps(y);
}
// Range-reduced double atanh series, with per-lane libm fallback
// whenever a conservative absolute error interval touches a float midpoint.
// This is an experimental source-only candidate, not a shipping proof.
WARPI __m128 guardedLod4(__m256d q) noexcept {
    const auto one=_mm256_set1_pd(1.);
    auto rate=_mm256_mul_pd(q,_mm256_set1_pd(1024.));
    const int below=_mm256_movemask_pd(_mm256_cmp_pd(rate,one,_CMP_LE_OQ));
    if(below==15)return _mm_setzero_ps();
    const int above=_mm256_movemask_pd(_mm256_cmp_pd(rate,_mm256_set1_pd(256.),_CMP_GE_OQ));
    const unsigned active=15u & ~(unsigned(below)|unsigned(above));
    const unsigned rest=active&(active-1u);
    if((rest&(rest-1u))==0u)return referenceLod4(q);
    auto r=_mm256_min_pd(_mm256_max_pd(rate,one),_mm256_set1_pd(256.));
    auto bits=_mm256_castpd_si256(r);
    auto mantissa=_mm256_castsi256_pd(_mm256_or_si256(_mm256_and_si256(bits,_mm256_set1_epi64x(0xfffffffffffffLL)),_mm256_set1_epi64x(0x3ff0000000000000LL)));
    auto expBits=_mm256_srli_epi64(bits,52);
    auto exp32=_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(expBits,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));
    auto exponent=_mm256_cvtepi32_pd(_mm_sub_epi32(exp32,_mm_set1_epi32(1023)));
    auto upper=_mm256_cmp_pd(mantissa,_mm256_set1_pd(1.4142135623730950488),_CMP_GT_OQ);
    mantissa=_mm256_blendv_pd(mantissa,_mm256_mul_pd(mantissa,_mm256_set1_pd(.5)),upper);
    exponent=_mm256_add_pd(exponent,_mm256_and_pd(upper,one));
    auto t=_mm256_div_pd(_mm256_sub_pd(mantissa,one),_mm256_add_pd(mantissa,one)),ts=_mm256_mul_pd(t,t);
    auto p=_mm256_set1_pd(1./19.);
    for(int k=17;k>=3;k-=2)p=_mm256_add_pd(_mm256_set1_pd(1./k),_mm256_mul_pd(ts,p));
    auto v=_mm256_add_pd(exponent,_mm256_mul_pd(_mm256_set1_pd(2.8853900817779268),_mm256_mul_pd(t,_mm256_add_pd(one,_mm256_mul_pd(ts,p)))));
    auto f=_mm256_cvtpd_ps(v);
    auto prev=_mm_castsi128_ps(_mm_sub_epi32(_mm_castps_si128(f),_mm_set1_epi32(1)));
    auto next=_mm_castsi128_ps(_mm_add_epi32(_mm_castps_si128(f),_mm_set1_epi32(1)));
    auto d=_mm256_cvtps_pd(f);
    auto lo=_mm256_mul_pd(_mm256_add_pd(d,_mm256_cvtps_pd(prev)),_mm256_set1_pd(.5));
    auto hi=_mm256_mul_pd(_mm256_add_pd(d,_mm256_cvtps_pd(next)),_mm256_set1_pd(.5));
    auto eps=_mm256_set1_pd(2.e-13);
    auto safe=_mm256_and_pd(_mm256_cmp_pd(v,_mm256_add_pd(lo,eps),_CMP_GT_OQ),_mm256_cmp_pd(v,_mm256_sub_pd(hi,eps),_CMP_LT_OQ));
    int fallback=(~_mm256_movemask_pd(safe))&15&~(below|above);
    if(fallback){
        alignas(32) double x[4];_mm256_store_pd(x,rate);
        alignas(16) float y[4];_mm_store_ps(y,f);
        for(int j=0;j<4;++j)if(fallback&(1<<j))y[j]=float(std::log2(x[j]));
        f=_mm_load_ps(y);
    }
    return f;
}
WARPI __m128 tableGuardedLod4(__m256d q) noexcept {
    const auto one=_mm256_set1_pd(1.);
    auto rate=_mm256_mul_pd(q,_mm256_set1_pd(1024.));
    const int below=_mm256_movemask_pd(_mm256_cmp_pd(rate,one,_CMP_LE_OQ));
    if(below==15)return _mm_setzero_ps();
    const int above=_mm256_movemask_pd(_mm256_cmp_pd(rate,_mm256_set1_pd(256.),_CMP_GE_OQ));
    const unsigned active=15u & ~(unsigned(below)|unsigned(above));
    const unsigned rest=active&(active-1u);
    if((rest&(rest-1u))==0u)return referenceLod4(q);
    auto r=_mm256_min_pd(_mm256_max_pd(rate,one),_mm256_set1_pd(256.));
    auto bits=_mm256_castpd_si256(r);
    auto mantissa=_mm256_castsi256_pd(_mm256_or_si256(_mm256_and_si256(bits,_mm256_set1_epi64x(0xfffffffffffffLL)),_mm256_set1_epi64x(0x3ff0000000000000LL)));
    auto expBits=_mm256_srli_epi64(bits,52);
    auto exp32=_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(expBits,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));
    auto exponent=_mm256_cvtepi32_pd(_mm_sub_epi32(exp32,_mm_set1_epi32(1023)));
    // Local alternative: 16 exact binary centre points in [1,2).
    // |t|<=1/33; degree eight log1p has analytic tail below 4e-15.
    // Same guarded scalar fallback near each float rounding midpoint.
    alignas(32) static constexpr double inverses[16]={0.96969696969696972,0.91428571428571426,0.86486486486486491,0.82051282051282048,0.78048780487804881,0.7441860465116279,0.71111111111111114,0.68085106382978722,0.65306122448979587,0.62745098039215685,0.60377358490566035,0.58181818181818179,0.56140350877192979,0.5423728813559322,0.52459016393442626,0.50793650793650791};
    alignas(32) static constexpr double logarithms[16]={0.044394119358453436,0.12928301694496647,0.20945336562894978,0.28540221886224837,0.35755200461808367,0.42626475470209796,0.49185309632967472,0.55458885167763738,0.61470984411520824,0.67242534197149562,0.7279204545631992,0.7813597135246596,0.83289001416474162,0.88264304936184124,0.93073733756288624,0.97727992349991644};
    auto idx64=_mm256_and_si256(_mm256_srli_epi64(bits,48),_mm256_set1_epi64x(15));
    auto idx=_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(idx64,_mm256_setr_epi32(0,2,4,6,0,2,4,6)));
    auto centre=_mm256_add_pd(_mm256_set1_pd(1.03125),_mm256_mul_pd(_mm256_cvtepi32_pd(idx),_mm256_set1_pd(.0625)));
    auto t=_mm256_mul_pd(_mm256_sub_pd(mantissa,centre),_mm256_i32gather_pd(inverses,idx,8));
    auto poly=_mm256_set1_pd(-1./8.);
    for(int k=7;k>=2;--k)poly=_mm256_add_pd(_mm256_set1_pd((k&1?1.:-1.)/k),_mm256_mul_pd(t,poly));
    auto log1p=_mm256_mul_pd(t,_mm256_add_pd(one,_mm256_mul_pd(t,poly)));
    auto v=_mm256_add_pd(exponent,_mm256_add_pd(_mm256_i32gather_pd(logarithms,idx,8),_mm256_mul_pd(_mm256_set1_pd(1.4426950408889634),log1p)));
    v=_mm256_blendv_pd(v,_mm256_setzero_pd(),_mm256_cmp_pd(rate,one,_CMP_LE_OQ));
    v=_mm256_blendv_pd(v,_mm256_set1_pd(8.),_mm256_cmp_pd(rate,_mm256_set1_pd(256.),_CMP_GE_OQ));
    auto f=_mm256_cvtpd_ps(v);
    auto prev=_mm_castsi128_ps(_mm_sub_epi32(_mm_castps_si128(f),_mm_set1_epi32(1)));
    auto next=_mm_castsi128_ps(_mm_add_epi32(_mm_castps_si128(f),_mm_set1_epi32(1)));
    auto d=_mm256_cvtps_pd(f);
    auto lo=_mm256_mul_pd(_mm256_add_pd(d,_mm256_cvtps_pd(prev)),_mm256_set1_pd(.5));
    auto hi=_mm256_mul_pd(_mm256_add_pd(d,_mm256_cvtps_pd(next)),_mm256_set1_pd(.5));
    auto eps=_mm256_set1_pd(2.e-13);
    auto safe=_mm256_and_pd(_mm256_cmp_pd(v,_mm256_add_pd(lo,eps),_CMP_GT_OQ),_mm256_cmp_pd(v,_mm256_sub_pd(hi,eps),_CMP_LT_OQ));
    int fallback=(~_mm256_movemask_pd(safe))&15&~(below|above);
    if(fallback){
        alignas(32) double x[4];_mm256_store_pd(x,rate);
        alignas(16) float y[4];_mm_store_ps(y,f);
        for(int j=0;j<4;++j)if(fallback&(1<<j))y[j]=float(std::log2(x[j]));
        f=_mm_load_ps(y);
    }
    return f;
}
WARPFN void guardedLodTest(const double* q,float* out) noexcept {
    _mm_storeu_ps(out,guardedLod4(_mm256_loadu_pd(q)));
}
template<int Mode,int Guarded>
WARPI void vectorWarp16(double* phase,const double* rateRatios,const double* spreads,const float* weights,const float* stereo,
 double rate,double detuneOffset,float amount,float modulator,bool samePriorMode,float priorAmount,float priorModulator,
 const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
    const auto one=_mm256_set1_pd(1.),scale=_mm256_set1_pd(512.);
    const auto rate4=_mm256_set1_pd(rate),off=_mm256_set1_pd(detuneOffset);
    const auto zeroD=_mm256_setzero_pd();const auto zeroF=_mm256_setzero_ps();const auto maxMip=_mm256_set1_epi32(8),oneI=_mm256_set1_epi32(1),mask511=_mm256_set1_epi32(511);
    const auto level8=_mm256_set1_ps(level),width8=_mm256_set1_ps(width),fm=_mm256_set1_ps(frame.band.frameMix);
    const double shift=double(modulator*amount)*1.5,derivative=1.5*(double(amount)*modulator-double(priorAmount)*priorModulator);
    const double warpScale=Mode==2?1.+amount:Mode==3?.5/(.5-.45*amount):1.;
    const double split=.5+.45*amount;
    for(int i=0;i<16;i+=8){
        auto incA=_mm256_mul_pd(_mm256_mul_pd(rate4,_mm256_loadu_pd(rateRatios+i)),_mm256_add_pd(one,_mm256_mul_pd(off,_mm256_loadu_pd(spreads+i))));
        auto incB=_mm256_mul_pd(_mm256_mul_pd(rate4,_mm256_loadu_pd(rateRatios+i+4)),_mm256_add_pd(one,_mm256_mul_pd(off,_mm256_loadu_pd(spreads+i+4))));
        auto a=_mm256_add_pd(_mm256_loadu_pd(phase+i),incA),b=_mm256_add_pd(_mm256_loadu_pd(phase+i+4),incB);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phase+i,a);_mm256_storeu_pd(phase+i+4,b);
        auto qa=incA,qb=incB;
        if constexpr(Mode==1||Mode==4){
            if(samePriorMode){qa=_mm256_andnot_pd(_mm256_set1_pd(-0.),_mm256_add_pd(qa,_mm256_set1_pd(derivative)));qb=_mm256_andnot_pd(_mm256_set1_pd(-0.),_mm256_add_pd(qb,_mm256_set1_pd(derivative)));}
            a=_mm256_add_pd(a,_mm256_set1_pd(shift));b=_mm256_add_pd(b,_mm256_set1_pd(shift));
            a=_mm256_sub_pd(a,_mm256_floor_pd(a));b=_mm256_sub_pd(b,_mm256_floor_pd(b));
        }else if constexpr(Mode==2){
            qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));
            // The scalar expression has float 1+amount and 1-amount
            // before promotion to double for the phase arithmetic.
            const auto half=_mm256_set1_pd(.5),plus=_mm256_set1_pd(double(1+amount)),minus=_mm256_set1_pd(double(1-amount));
            const auto x=_mm256_set1_pd(.5*(1+amount));
            a=_mm256_blendv_pd(_mm256_add_pd(x,_mm256_mul_pd(_mm256_sub_pd(a,half),minus)),_mm256_mul_pd(a,plus),_mm256_cmp_pd(a,half,_CMP_LT_OQ));
            b=_mm256_blendv_pd(_mm256_add_pd(x,_mm256_mul_pd(_mm256_sub_pd(b,half),minus)),_mm256_mul_pd(b,plus),_mm256_cmp_pd(b,half,_CMP_LT_OQ));
        }else if constexpr(Mode==3){
            qa=_mm256_mul_pd(qa,_mm256_set1_pd(warpScale));qb=_mm256_mul_pd(qb,_mm256_set1_pd(warpScale));
            const auto half=_mm256_set1_pd(.5),split4=_mm256_set1_pd(split),tail=_mm256_set1_pd(1-split);
            a=_mm256_blendv_pd(_mm256_add_pd(half,_mm256_div_pd(_mm256_mul_pd(half,_mm256_sub_pd(a,split4)),tail)),_mm256_div_pd(_mm256_mul_pd(half,a),split4),_mm256_cmp_pd(a,split4,_CMP_LT_OQ));
            b=_mm256_blendv_pd(_mm256_add_pd(half,_mm256_div_pd(_mm256_mul_pd(half,_mm256_sub_pd(b,split4)),tail)),_mm256_div_pd(_mm256_mul_pd(half,b),split4),_mm256_cmp_pd(b,split4,_CMP_LT_OQ));
        }
        // Warped phase may equal one after exact rounding. Match original
        // conditional wrap before the table index calculation.
        if constexpr(Mode==2||Mode==3){a=_mm256_sub_pd(a,_mm256_floor_pd(a));b=_mm256_sub_pd(b,_mm256_floor_pd(b));}
        if constexpr(Mode!=0){qa=_mm256_min_pd(_mm256_set1_pd(.499),qa);qb=_mm256_min_pd(_mm256_set1_pd(.499),qb);}
        const auto pa=_mm256_mul_pd(a,scale),pb=_mm256_mul_pd(b,scale);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=warpTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(warpTableConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        auto loda=Guarded==2?tableGuardedLod4(qa):Guarded==1?guardedLod4(qa):referenceLod4(qa),lodb=Guarded==2?tableGuardedLod4(qb):Guarded==1?guardedLod4(qb):referenceLod4(qb);
        const auto lod=warpTableConcatPs(loda,lodb);
        const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
        const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
        const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
        const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
        const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
        const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
        auto value=warpTableInterpolation(frame.band.first,lx,ly,frac);
        if(mixMip){const auto alt=warpTableInterpolation(frame.band.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
        if(frame.band.frameMix!=0.f){
            auto other=warpTableInterpolation(frame.band.second,lx,ly,frac);
            if(mixMip){const auto alt=warpTableInterpolation(frame.band.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
            value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
        }
        // FM derivative can be exactly zero; that is the original raw-bank
        // case, not mip zero. Preserve it per lane.
        const auto zerosA=_mm256_cmp_pd(qa,zeroD,_CMP_EQ_OQ),zerosB=_mm256_cmp_pd(qb,zeroD,_CMP_EQ_OQ);
        if(_mm256_movemask_pd(zerosA)||_mm256_movemask_pd(zerosB)){
            auto rv=warpTableInterpolation(frame.rawFirst,x,y,frac);
            if(frame.band.frameMix!=0.f){auto other=warpTableInterpolation(frame.rawSecond,x,y,frac);rv=_mm256_add_ps(rv,_mm256_mul_ps(fm,_mm256_sub_ps(other,rv)));}
            // Concatenate all four mask bits for each group (not truncated).
            const auto ma=_mm_unpacklo_epi64(_mm_shuffle_epi32(_mm256_castsi256_si128(_mm256_castpd_si256(zerosA)),_MM_SHUFFLE(2,0,2,0)),_mm_shuffle_epi32(_mm256_extracti128_si256(_mm256_castpd_si256(zerosA),1),_MM_SHUFFLE(2,0,2,0)));
            const auto mb=_mm_unpacklo_epi64(_mm_shuffle_epi32(_mm256_castsi256_si128(_mm256_castpd_si256(zerosB)),_MM_SHUFFLE(2,0,2,0)),_mm_shuffle_epi32(_mm256_extracti128_si256(_mm256_castpd_si256(zerosB),1),_MM_SHUFFLE(2,0,2,0)));
            value=_mm256_blendv_ps(value,rv,_mm256_castsi256_ps(warpTableConcatI(ma,mb)));
        }
        const auto mid=_mm256_mul_ps(value,_mm256_mul_ps(level8,_mm256_loadu_ps(weights+i)));
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(mid,width8),_mm256_loadu_ps(stereo+i));
        alignas(32) float m[8],s[8];_mm256_store_ps(m,mid);_mm256_store_ps(s,sides);
        for(int j=0;j<8;++j)raw+=m[j];for(int j=0;j<8;++j)side+=s[j];
    }
}
WARPFN void renderVectorWarp16(double* p,const double* ratios,const double* spreads,const float* weights,const float* stereo,
 double rate,double offset,int mode,float amount,float modulator,bool prior,float priorAmount,float priorModulator,
 const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
 // Caller establishes normalized phases, 16 positive nonzero gains, width,
 // finite inputs, actual increments in (0,.5). Full 16 taps remain active.
 switch(mode){
 case 0:vectorWarp16<0,false>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 1:case 4:vectorWarp16<1,false>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 2:vectorWarp16<2,false>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 3:vectorWarp16<3,false>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 }
}
WARPFN void renderVectorWarp16Guarded(double* p,const double* ratios,const double* spreads,const float* weights,const float* stereo,
 double rate,double offset,int mode,float amount,float modulator,bool prior,float priorAmount,float priorModulator,
 const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
 // Caller establishes normalized phases, 16 positive nonzero gains, width,
 // finite inputs, actual increments in (0,.5). Full 16 taps remain active.
 switch(mode){
 case 0:vectorWarp16<0,true>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 1:case 4:vectorWarp16<1,true>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 2:vectorWarp16<2,true>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 3:vectorWarp16<3,true>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 }
}
WARPFN void renderVectorWarp16Table(double* p,const double* ratios,const double* spreads,const float* weights,const float* stereo,
 double rate,double offset,int mode,float amount,float modulator,bool prior,float priorAmount,float priorModulator,
 const WarpedFrameRead& frame,float level,float width,float& raw,float& side) noexcept {
 // Caller establishes normalized phases, 16 positive nonzero gains, width,
 // finite inputs, actual increments in (0,.5). Full 16 taps remain active.
 switch(mode){
 case 0:vectorWarp16<0,2>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 1:case 4:vectorWarp16<1,2>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 2:vectorWarp16<2,2>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 case 3:vectorWarp16<3,2>(p,ratios,spreads,weights,stereo,rate,offset,amount,modulator,prior,priorAmount,priorModulator,frame,level,width,raw,side);break;
 }
}
WARPFN void tableGuardedLodTest(const double* q,float* out) noexcept{_mm_storeu_ps(out,tableGuardedLod4(_mm256_loadu_pd(q)));}
#undef WARPFN
#undef WARPI
}
#endif


