#include "PackedTable16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::packednotepacket {
struct alignas(32) Bank8 {double phases[16][8];};
inline void load(Bank8& bank,double* const* phases) noexcept {
    for(int t=0;t<16;++t)for(int n=0;n<8;++n)bank.phases[t][n]=phases[n][t];
}
inline void store(const Bank8& bank,double* const* phases) noexcept {
    for(int t=0;t<16;++t)for(int n=0;n<8;++n)phases[n][t]=bank.phases[t][n];
}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 adjTableConcatPs(__m128 x,__m128 y) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256i adjTableConcatI(__m128i x,__m128i y) noexcept {return _mm256_inserti128_si256(_mm256_castsi128_si256(x),y,1);}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline __m256 adjTableInterpolation(const uint64_t* ptr,__m256i x,__m256i /*y*/,__m256 frac) noexcept {
    const auto a=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_castsi256_si128(x),8);
    const auto b=_mm256_i32gather_epi64(reinterpret_cast<const long long*>(ptr),_mm256_extracti128_si256(x,1),8);
    const auto lo=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(a,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto hi=_mm256_castsi256_ps(_mm256_permutevar8x32_epi32(b,_mm256_setr_epi32(0,2,4,6,1,3,5,7)));
    const auto first=_mm256_permute2f128_ps(lo,hi,0x20),diff=_mm256_permute2f128_ps(lo,hi,0x31);
    return _mm256_add_ps(first,_mm256_mul_ps(frac,diff));
}
#if !defined(_MSC_VER)
__attribute__((target("avx2"),always_inline))
#endif
inline void table(Bank8& bank,const double* rates,const double* logs,const float* weights,const float* stereo,const double* pitch,const double* baseLod,bool allTopMip,const PackedFrameRead& frame,const float* level,const float* width,float* raw,float* rawSide) noexcept {
    const auto one=_mm256_set1_pd(1.);
    const auto pitchA=_mm256_loadu_pd(pitch),pitchB=_mm256_loadu_pd(pitch+4),baseA=_mm256_loadu_pd(baseLod),baseB=_mm256_loadu_pd(baseLod+4);
    const auto gain8=_mm256_loadu_ps(level),width8=_mm256_loadu_ps(width),fm=_mm256_set1_ps(frame.frameMix),zeroF=_mm256_setzero_ps();
    const auto size=_mm256_set1_pd(512.);
    const auto mask511=_mm256_set1_epi32(511),oneI=_mm256_set1_epi32(1),maxMip=_mm256_set1_epi32(8);
    auto mid=_mm256_loadu_ps(raw),sideAcc=_mm256_loadu_ps(rawSide);
    for(int i=0;i<16;++i){
        double* p=bank.phases[i];
        double* q=p+4;
        const auto rr=_mm256_set1_pd(rates[i]);
        const auto stepA=_mm256_mul_pd(pitchA,rr),stepB=_mm256_mul_pd(pitchB,rr);
        auto a=_mm256_add_pd(_mm256_load_pd(p),stepA),b=_mm256_add_pd(_mm256_load_pd(q),stepB);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(p,a);_mm256_store_pd(q,b);
        const auto pa=_mm256_mul_pd(a,size),pb=_mm256_mul_pd(b,size);
        const auto ia=_mm256_cvttpd_epi32(pa),ib=_mm256_cvttpd_epi32(pb);
        const auto frac=adjTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(pa,_mm256_cvtepi32_pd(ia))),_mm256_cvtpd_ps(_mm256_sub_pd(pb,_mm256_cvtepi32_pd(ib))));
        const auto x=_mm256_and_si256(adjTableConcatI(ia,ib),mask511),y=_mm256_and_si256(_mm256_add_epi32(x,oneI),mask511);
        __m256 value;
        if(allTopMip){
            value=adjTableInterpolation(frame.first,x,y,frac);
            if(frame.frameMix!=0.f){const auto other=adjTableInterpolation(frame.second,x,y,frac);value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));}
        }else{
            const auto lod=_mm256_max_ps(zeroF,_mm256_min_ps(_mm256_set1_ps(8.f),adjTableConcatPs(
                _mm256_cvtpd_ps(_mm256_add_pd(baseA,_mm256_set1_pd(logs[i]))),
                _mm256_cvtpd_ps(_mm256_add_pd(baseB,_mm256_set1_pd(logs[i]))))));
            const auto mip=_mm256_cvttps_epi32(lod),mipNext=_mm256_min_epi32(maxMip,_mm256_add_epi32(mip,oneI));
            const auto lodFrac=_mm256_sub_ps(lod,_mm256_cvtepi32_ps(mip));
            const auto loIdx=_mm256_slli_epi32(mip,9),hiIdx=_mm256_slli_epi32(mipNext,9);
            const auto lx=_mm256_add_epi32(loIdx,x),ly=_mm256_add_epi32(loIdx,y),hx=_mm256_add_epi32(hiIdx,x),hy=_mm256_add_epi32(hiIdx,y);
            const auto noMipMix=_mm256_cmp_ps(lodFrac,zeroF,_CMP_EQ_OQ);
            const bool mixMip=_mm256_movemask_ps(noMipMix)!=255;
            value=adjTableInterpolation(frame.first,lx,ly,frac);
            if(mixMip){const auto alt=adjTableInterpolation(frame.first,hx,hy,frac);value=_mm256_blendv_ps(_mm256_add_ps(value,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,value))),value,noMipMix);}
            if(frame.frameMix!=0.f){
                auto other=adjTableInterpolation(frame.second,lx,ly,frac);
                if(mixMip){const auto alt=adjTableInterpolation(frame.second,hx,hy,frac);other=_mm256_blendv_ps(_mm256_add_ps(other,_mm256_mul_ps(lodFrac,_mm256_sub_ps(alt,other))),other,noMipMix);}
                value=_mm256_add_ps(value,_mm256_mul_ps(fm,_mm256_sub_ps(other,value)));
            }
        }
        const auto gains=_mm256_mul_ps(gain8,_mm256_set1_ps(weights[i])),tap=_mm256_mul_ps(value,gains);
        const auto sides=_mm256_mul_ps(_mm256_mul_ps(tap,width8),_mm256_set1_ps(stereo[i]));
        mid=_mm256_add_ps(mid,tap);sideAcc=_mm256_add_ps(sideAcc,sides);
    }
    _mm256_storeu_ps(raw,mid);_mm256_storeu_ps(rawSide,sideAcc);
}
}

namespace infinity {
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderPackedNotePacket8(double* const phases[8],const double* rates,const double* logs,
    const float* weights,const float* stereo,const double* pitch,const double* baseLod,
    bool allTopMip,const PackedFrameRead& frame,const float* level,const float* width,
    float* raw,float* rawSide) noexcept {
    packednotepacket::Bank8 bank;
    packednotepacket::load(bank,phases);
    packednotepacket::table(bank,rates,logs,weights,stereo,pitch,baseLod,allTopMip,frame,level,width,raw,rawSide);
    packednotepacket::store(bank,phases);
}
}
#endif
