#include "PhaseMajor25.h"
#include "TransposeTime20.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::phase25 {
#if defined(_MSC_VER)
#define C25_INLINE __forceinline
#define C25_TARGET __declspec(noinline)
#else
#define C25_INLINE inline __attribute__((target("avx2"),always_inline))
#define C25_TARGET __attribute__((target("avx2"),noinline))
#endif
static C25_INLINE __m256 concat(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
static C25_INLINE __m256i concatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
static C25_INLINE __m256 lerp(__m256 a,__m256 b,__m256 t) noexcept{return _mm256_add_ps(a,_mm256_mul_ps(t,_mm256_sub_ps(b,a)));}
static C25_INLINE __m256 eval(__m256 a,__m256 slope,__m256 t) noexcept{return _mm256_add_ps(a,_mm256_mul_ps(t,slope));}
static C25_INLINE __m256 read4(const float* p,const int* ix,__m256 frac,__m256 lod,__m256 noMix,bool mix) noexcept {
    __m128 a=_mm_loadu_ps(p+ix[0]),b=_mm_loadu_ps(p+ix[1]),c=_mm_loadu_ps(p+ix[2]),d=_mm_loadu_ps(p+ix[3]);
    __m128 e=_mm_loadu_ps(p+ix[4]),f=_mm_loadu_ps(p+ix[5]),g=_mm_loadu_ps(p+ix[6]),h=_mm_loadu_ps(p+ix[7]);
    _MM_TRANSPOSE4_PS(a,b,c,d);_MM_TRANSPOSE4_PS(e,f,g,h);
    auto low=eval(concat(a,e),concat(b,f),frac);
    if(!mix)return low;
    auto hi=eval(concat(c,g),concat(d,h),frac);
    return _mm256_blendv_ps(lerp(low,hi,lod),low,noMix);
}
template<bool compact> static C25_INLINE __m256 read8(const float* p,const int* ix,__m256 frac,__m256 lod,__m256 noMix,bool mix,__m256 fm,bool morph) noexcept {
    __m256 x[8];
    for(int i=0;i<8;++i)x[i]=compact?_mm256_loadu_ps(p+ix[i]):_mm256_load_ps(p+ix[i]);
    const auto t0=_mm256_unpacklo_ps(x[0],x[1]),t1=_mm256_unpackhi_ps(x[0],x[1]);
    const auto t2=_mm256_unpacklo_ps(x[2],x[3]),t3=_mm256_unpackhi_ps(x[2],x[3]);
    const auto t4=_mm256_unpacklo_ps(x[4],x[5]),t5=_mm256_unpackhi_ps(x[4],x[5]);
    const auto t6=_mm256_unpacklo_ps(x[6],x[7]),t7=_mm256_unpackhi_ps(x[6],x[7]);
    const auto s0=_mm256_shuffle_ps(t0,t2,0x44),s1=_mm256_shuffle_ps(t0,t2,0xee);
    const auto s2=_mm256_shuffle_ps(t1,t3,0x44),s3=_mm256_shuffle_ps(t1,t3,0xee);
    const auto s4=_mm256_shuffle_ps(t4,t6,0x44),s5=_mm256_shuffle_ps(t4,t6,0xee);
    const auto s6=_mm256_shuffle_ps(t5,t7,0x44),s7=_mm256_shuffle_ps(t5,t7,0xee);
    auto a=eval(_mm256_permute2f128_ps(s0,s4,0x20),_mm256_permute2f128_ps(s1,s5,0x20),frac);
    if(mix){
        auto ah=eval(compact?_mm256_permute2f128_ps(s0,s4,0x31):_mm256_permute2f128_ps(s2,s6,0x20),compact?_mm256_permute2f128_ps(s1,s5,0x31):_mm256_permute2f128_ps(s3,s7,0x20),frac);
        a=_mm256_blendv_ps(lerp(a,ah,lod),a,noMix);
    }
    if(!morph)return a;
    auto b=eval(compact?_mm256_permute2f128_ps(s2,s6,0x20):_mm256_permute2f128_ps(s0,s4,0x31),compact?_mm256_permute2f128_ps(s3,s7,0x20):_mm256_permute2f128_ps(s1,s5,0x31),frac);
    if(mix){auto bh=eval(_mm256_permute2f128_ps(s2,s6,0x31),_mm256_permute2f128_ps(s3,s7,0x31),frac);b=_mm256_blendv_ps(lerp(b,bh,lod),b,noMix);}
    return lerp(a,b,fm);
}
template<int Mode>
#if !defined(_MSC_VER)
__attribute__((target("avx2"),noinline))
#endif
void table8(double* phases,const double* rates,const double* logs,const float* weights,const float* stereo,
    const double* pitch,const double* lods,const bool* allTopMip,const BuiltinFrameRead& frame,const Frame* first,const Frame* second,const Pair* pair,const CompactPair* compact,
    const float* level,const float* width,float* raw,float* rawSide) noexcept {
    const auto one=_mm256_set1_pd(1.);const auto fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    for(int i=0;i<16;i+=8){
        auto a=_mm256_load_pd(phases+i),b=_mm256_load_pd(phases+i+4);
        const auto rA=_mm256_loadu_pd(rates+i),rB=_mm256_loadu_pd(rates+i+4);
        const auto logA=_mm256_loadu_pd(logs+i),logB=_mm256_loadu_pd(logs+i+4);
        const auto wgt=_mm256_loadu_ps(weights+i),st=_mm256_loadu_ps(stereo+i);
        constexpr int chunk=Mode==4?4:8;
        for(int start=0;start<8;start+=chunk){
        __m256 m[chunk],s[chunk];
        for(int j=0;j<chunk;++j){const int t=start+j;
            const auto pitch4=_mm256_set1_pd(pitch[t]),base4=_mm256_set1_pd(lods[t]);
            const auto stepA=_mm256_mul_pd(pitch4,rA),stepB=_mm256_mul_pd(pitch4,rB);
            a=_mm256_add_pd(a,stepA);b=_mm256_add_pd(b,stepB);
            a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
            b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=concat(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(concatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        auto mip=_mm256_setzero_si256();auto lodFrac=zeroF;
        if(!allTopMip[t]){
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),concat(
                _mm256_cvtpd_ps(_mm256_add_pd(base4,logA)),
                _mm256_cvtpd_ps(_mm256_add_pd(base4,logB)))));
            mip=_mm256_cvttps_epi32(lod);lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
        }
        const auto noMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
        const bool mixMip=_mm256_movemask_ps(noMix)!=255;
        if constexpr(Mode==1){
            auto off=_mm256_add_epi32(_mm256_mullo_epi32(x,_mm256_set1_epi32(Frame::stride)),_mm256_slli_epi32(mip,1));
            alignas(32) int ix[8];_mm256_store_si256(reinterpret_cast<__m256i*>(ix),off);
            value=read4(first->data.data(),ix,frac,lodFrac,noMix,mixMip);
            if(frame.frameMix!=0.f){const auto other=read4(second->data.data(),ix,frac,lodFrac,noMix,mixMip);value=lerp(value,other,fm);}
        }else if constexpr(Mode==2){
            auto ixv=_mm256_slli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(x,_mm256_set1_epi32(9)),mip),3);
            alignas(32) int ix[8];_mm256_store_si256(reinterpret_cast<__m256i*>(ix),ixv);
            value=read8<false>(pair->data.data(),ix,frac,lodFrac,noMix,mixMip,fm,frame.frameMix!=0.f);
        }else{
            auto ixv=_mm256_slli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(x,_mm256_set1_epi32(10)),mip),2);
            alignas(32) int ix[8];_mm256_store_si256(reinterpret_cast<__m256i*>(ix),ixv);
            value=read8<true>(compact->data.data(),ix,frac,lodFrac,noMix,mixMip,fm,frame.frameMix!=0.f);
        }
            m[j]=_mm256_mul_ps(value,_mm256_mul_ps(_mm256_set1_ps(level[t]),wgt));
            s[j]=_mm256_mul_ps(_mm256_mul_ps(m[j],_mm256_set1_ps(width[t])),st);
        }
        if constexpr(chunk==8){
            _mm256_storeu_ps(raw+start,temporal::sumTranspose8(m,_mm256_loadu_ps(raw+start)));
            _mm256_storeu_ps(rawSide+start,temporal::sumTranspose8(s,_mm256_loadu_ps(rawSide+start)));
        }else{
            _mm_storeu_ps(raw+start,temporal::sumTranspose4(m,_mm_loadu_ps(raw+start)));
            _mm_storeu_ps(rawSide+start,temporal::sumTranspose4(s,_mm_loadu_ps(rawSide+start)));
        }
        }
        _mm256_store_pd(phases+i,a);_mm256_store_pd(phases+i+4,b);
    }
}

// Mode 5: lane=time, scalar canonical phase recurrence, SIMD LOD,
// interpolation and ordered sum. Avoid the two output transposes.
template<> C25_TARGET void table8<5>(double* phases,const double* ratios,const double* logs,const float* weights,const float* stereo,
 const double* pitch,const double* lods,const bool* allTopMip,const BuiltinFrameRead& frame,const Frame*,const Frame*,const Pair*,const CompactPair* compact,
 const float* level,const float* width,float* raw,float* rawSide) noexcept {
    const auto size=_mm256_set1_pd(512.);const auto zeroF=_mm256_setzero_ps(),fm=_mm256_set1_ps(frame.frameMix);
    const auto w=_mm256_loadu_ps(width),gain=_mm256_loadu_ps(level);
    auto mid=_mm256_loadu_ps(raw),side=_mm256_loadu_ps(rawSide);
    const auto lod0=_mm256_loadu_pd(lods),lod1=_mm256_loadu_pd(lods+4);
    const auto top=_mm256_castsi256_ps(_mm256_setr_epi32(-int(allTopMip[0]),-int(allTopMip[1]),-int(allTopMip[2]),-int(allTopMip[3]),-int(allTopMip[4]),-int(allTopMip[5]),-int(allTopMip[6]),-int(allTopMip[7])));
    const bool allTop=_mm256_movemask_ps(top)==255;
    for(int i=0;i<16;++i){
        alignas(32) double path[8];
        double p=phases[i],r=ratios[i];
        for(int t=0;t<8;++t){
            p+=pitch[t]*r;p-=p>=1.?1.:0.;path[t]=p;
        }
        phases[i]=p;
        const auto pa=_mm256_mul_pd(_mm256_load_pd(path),size),pb=_mm256_mul_pd(_mm256_load_pd(path+4),size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=concat(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(concatI(ia,ib),_mm256_set1_epi32(511));
        auto mip=_mm256_setzero_si256();auto lodFrac=zeroF;
        if(!allTop){
            const auto l=_mm256_set1_pd(logs[i]);
            auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),concat(_mm256_cvtpd_ps(_mm256_add_pd(lod0,l)),_mm256_cvtpd_ps(_mm256_add_pd(lod1,l)))));
            lod=_mm256_andnot_ps(top,lod);
            mip=_mm256_cvttps_epi32(lod);lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
        }
        const auto noMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);const bool mixMip=_mm256_movemask_ps(noMix)!=255;
        auto ixv=_mm256_slli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(x,_mm256_set1_epi32(10)),mip),2);
        alignas(32) int ix[8];_mm256_store_si256(reinterpret_cast<__m256i*>(ix),ixv);
        const auto value=read8<true>(compact->data.data(),ix,frac,lodFrac,noMix,mixMip,fm,frame.frameMix!=0.f);
        const auto m=_mm256_mul_ps(value,_mm256_mul_ps(gain,_mm256_set1_ps(weights[i])));
        const auto q=_mm256_mul_ps(_mm256_mul_ps(m,w),_mm256_set1_ps(stereo[i]));
        mid=_mm256_add_ps(mid,m);side=_mm256_add_ps(side,q);
    }
    _mm256_storeu_ps(raw,mid);_mm256_storeu_ps(rawSide,side);
}
template void table8<1>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const Frame*,const Frame*,const Pair*,const CompactPair*,const float*,const float*,float*,float*) noexcept;
template void table8<2>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const Frame*,const Frame*,const Pair*,const CompactPair*,const float*,const float*,float*,float*) noexcept;
template void table8<3>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const Frame*,const Frame*,const Pair*,const CompactPair*,const float*,const float*,float*,float*) noexcept;
template void table8<4>(double*,const double*,const double*,const float*,const float*,const double*,const double*,const bool*,const BuiltinFrameRead&,const Frame*,const Frame*,const Pair*,const CompactPair*,const float*,const float*,float*,float*) noexcept;
#undef C25_INLINE
#undef C25_TARGET
}
#endif
