#include "PackedTable16.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::packednotepacket {
struct alignas(32) Bank8 {double phases[16][8];};
#if defined(_MSC_VER)
#define INFINITY_PACKET_INLINE __forceinline
#else
#define INFINITY_PACKET_INLINE __attribute__((target("avx2"),always_inline)) inline
#endif
INFINITY_PACKET_INLINE void transpose4(const double* a,const double* b,const double* c,const double* d,
                       double* x,double* y,double* z,double* w) noexcept {
 const auto A=_mm256_load_pd(a), B=_mm256_load_pd(b), C=_mm256_load_pd(c),D=_mm256_load_pd(d);
 const auto ac=_mm256_unpacklo_pd(A,B),bd=_mm256_unpackhi_pd(A,B);
 const auto eg=_mm256_unpacklo_pd(C,D),fh=_mm256_unpackhi_pd(C,D);
 _mm256_store_pd(x,_mm256_permute2f128_pd(ac,eg,0x20));
 _mm256_store_pd(z,_mm256_permute2f128_pd(ac,eg,0x31));
 _mm256_store_pd(y,_mm256_permute2f128_pd(bd,fh,0x20));
 _mm256_store_pd(w,_mm256_permute2f128_pd(bd,fh,0x31));
}
INFINITY_PACKET_INLINE void load(Bank8& out,double* const* src) noexcept {
 for(int n=0;n<8;n+=4)for(int t=0;t<16;t+=4)
   transpose4(src[n]+t,src[n+1]+t,src[n+2]+t,src[n+3]+t,
              out.phases[t]+n,out.phases[t+1]+n,out.phases[t+2]+n,out.phases[t+3]+n);
}
INFINITY_PACKET_INLINE void store(const Bank8& in,double* const* dst) noexcept {
 for(int n=0;n<8;n+=4)for(int t=0;t<16;t+=4)
   transpose4(in.phases[t]+n,in.phases[t+1]+n,in.phases[t+2]+n,in.phases[t+3]+n,
              dst[n]+t,dst[n+1]+t,dst[n+2]+t,dst[n+3]+t);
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
INFINITY_PACKET_INLINE void saw(Bank8& bank,const double* rates,const float* weights,const float* stereo,
    const double* pitch,float edge,const float* level,const float* width,float* raw,float* side) noexcept {
    const auto one=_mm256_set1_pd(1.),pitchA=_mm256_loadu_pd(pitch),pitchB=_mm256_loadu_pd(pitch+4);
    const auto gain8=_mm256_loadu_ps(level),width8=_mm256_loadu_ps(width),oneF=_mm256_set1_ps(1.f),edge8=_mm256_set1_ps(edge);
    const auto lowW=_mm256_set1_ps(.0000001f),highW=_mm256_set1_ps(.49f);
    auto mid=_mm256_loadu_ps(raw),sides=_mm256_loadu_ps(side);
    for(int tap=0;tap<16;++tap){
        const auto rate=_mm256_set1_pd(rates[tap]);
        const auto da=_mm256_mul_pd(pitchA,rate),db=_mm256_mul_pd(pitchB,rate);
        auto a=_mm256_add_pd(_mm256_load_pd(bank.phases[tap]),da),b=_mm256_add_pd(_mm256_load_pd(bank.phases[tap]+4),db);
        a=_mm256_sub_pd(a,_mm256_and_pd(_mm256_cmp_pd(a,one,_CMP_GE_OQ),one));
        b=_mm256_sub_pd(b,_mm256_and_pd(_mm256_cmp_pd(b,one,_CMP_GE_OQ),one));
        _mm256_store_pd(bank.phases[tap],a);_mm256_store_pd(bank.phases[tap]+4,b);
        auto wave=adjTableConcatPs(_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(a,a),one)),_mm256_cvtpd_ps(_mm256_sub_pd(_mm256_add_pd(b,b),one)));
        if(edge!=0.f){
            const auto pos=adjTableConcatPs(_mm256_cvtpd_ps(a),_mm256_cvtpd_ps(b));
            const auto w=_mm256_max_ps(lowW,_mm256_min_ps(adjTableConcatPs(_mm256_cvtpd_ps(da),_mm256_cvtpd_ps(db)),highW));
            const auto rise=_mm256_cmp_ps(pos,w,_CMP_LT_OQ),fall=_mm256_cmp_ps(pos,_mm256_sub_ps(oneF,w),_CMP_GT_OQ);
            if(_mm256_movemask_ps(_mm256_or_ps(rise,fall))){
                const auto x=_mm256_div_ps(_mm256_sub_ps(pos,_mm256_and_ps(fall,oneF)),w);
                const auto sq=_mm256_mul_ps(x,x);
                const auto start=_mm256_sub_ps(_mm256_sub_ps(_mm256_add_ps(x,x),sq),oneF);
                const auto end=_mm256_add_ps(_mm256_add_ps(_mm256_add_ps(sq,x),x),oneF);
                wave=_mm256_sub_ps(wave,_mm256_mul_ps(edge8,_mm256_or_ps(_mm256_and_ps(rise,start),_mm256_and_ps(fall,end))));
            }
        }
        const auto levelTap=_mm256_mul_ps(wave,_mm256_mul_ps(gain8,_mm256_set1_ps(weights[tap])));
        const auto sideTap=_mm256_mul_ps(_mm256_mul_ps(levelTap,width8),_mm256_set1_ps(stereo[tap]));
        mid=_mm256_add_ps(mid,levelTap);sides=_mm256_add_ps(sides,sideTap);
    }
    _mm256_storeu_ps(raw,mid);_mm256_storeu_ps(side,sides);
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
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((target("avx2"),noinline))
#endif
void renderPositiveSawNotePacket8(double* const phases[8],const double* ratios,
    const float* weights,const float* stereo,const double* pitch,const float* level,
    const float* width,float* raw,float* rawSide) noexcept {
    packednotepacket::Bank8 bank;
    packednotepacket::load(bank,phases);
    packednotepacket::saw(bank,ratios,weights,stereo,pitch,1.f,level,width,raw,rawSide);
    packednotepacket::store(bank,phases);
}

}
#endif
