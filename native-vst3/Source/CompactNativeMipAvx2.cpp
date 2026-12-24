#include "CompactNativeMip.h"
#include <algorithm>
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#include <cstring>
namespace infinity::compactmip {
#if defined(_MSC_VER)
#define COMPACT_AVX2
#else
#define COMPACT_AVX2 __attribute__((target("avx2")))
#endif
namespace {
struct Phase4 { alignas(16) int index[4]; __m128 t,k0,k1,k2; };
COMPACT_AVX2 inline Phase4 prepare4(int size,__m256d phase) noexcept {
    Phase4 p;
    const auto x=_mm256_mul_pd(phase,_mm256_set1_pd(size));
    const auto i=_mm256_cvttpd_epi32(x);
    _mm_store_si128(reinterpret_cast<__m128i*>(p.index),i);
    p.t=_mm_sub_ps(_mm256_cvtpd_ps(_mm256_sub_pd(x,_mm256_cvtepi32_pd(i))),_mm_set1_ps(.5f));
    const auto z=_mm_mul_ps(p.t,p.t);
    const auto z025=_mm_sub_ps(z,_mm_set1_ps(.25f)),z225=_mm_sub_ps(z,_mm_set1_ps(2.25f)),z625=_mm_sub_ps(z,_mm_set1_ps(6.25f));
    p.k0=_mm_mul_ps(_mm_mul_ps(z225,z625),_mm_set1_ps(1.f/12.f));
    p.k1=_mm_mul_ps(_mm_mul_ps(_mm_xor_ps(z025,_mm_set1_ps(-0.f)),z625),_mm_set1_ps(1.f/8.f));
    p.k2=_mm_mul_ps(_mm_mul_ps(z025,z225),_mm_set1_ps(1.f/24.f));
    return p;
}
COMPACT_AVX2 inline __m128 value4(const float* table,const Phase4& p) noexcept {
    // Four contiguous original float quartets, last two samples via safe
    // adjacent pair loads. Five original guards suffice; never load 7/8.
    const auto* idx=p.index;
    auto a=_mm_loadu_ps(table+idx[0]),b=_mm_loadu_ps(table+idx[1]),c=_mm_loadu_ps(table+idx[2]),d=_mm_loadu_ps(table+idx[3]);
    _MM_TRANSPOSE4_PS(a,b,c,d);
    long long e0,e1,e2,e3;
    std::memcpy(&e0,table+idx[0]+4,sizeof(e0));std::memcpy(&e1,table+idx[1]+4,sizeof(e1));
    std::memcpy(&e2,table+idx[2]+4,sizeof(e2));std::memcpy(&e3,table+idx[3]+4,sizeof(e3));
    const auto lo=_mm_castsi128_ps(_mm_set_epi64x(e1,e0)),hi=_mm_castsi128_ps(_mm_set_epi64x(e3,e2));
    const auto e=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0)),f=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1));
    const auto even=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_add_ps(c,d),p.k0),_mm_mul_ps(_mm_add_ps(b,e),p.k1)),_mm_mul_ps(_mm_add_ps(a,f),p.k2));
    const auto odd=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(d,c),_mm_set1_ps(2.f)),p.k0),_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(e,b),_mm_set1_ps(2.f/3.f)),p.k1)),_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(f,a),_mm_set1_ps(.4f)),p.k2));
    return _mm_mul_ps(_mm_set1_ps(.5f),_mm_add_ps(even,_mm_mul_ps(p.t,odd)));
}
COMPACT_AVX2 inline __m128 band4(const float* ptr,int j,const Phase4& first,const Phase4& second,__m128 mix,bool blend) noexcept {
    auto a=value4(ptr+layout.offsets[j],first);
    if(!blend)return a;
    auto b=value4(ptr+layout.offsets[j+1],second);
    return _mm_blendv_ps(_mm_add_ps(a,_mm_mul_ps(mix,_mm_sub_ps(b,a))),a,_mm_cmpeq_ps(mix,_mm_setzero_ps()));
}
}
COMPACT_AVX2 void renderPositiveStack16Avx2(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side) noexcept {
    // Caller proves positive sub-Nyquist steps, wrapped phases, shared scan,
    // 16 taps, positive level/weights and width. A shared band is optional.
    // If a group straddles a band edge, keep the original exact scalar path.
    const float fp=scan*16.f;const int frame=int(fp)<15?int(fp):15;const float fm=fp-frame;
    const auto* ptr=bank+frame*layout.stride;
    const auto one=_mm256_set1_pd(1.);
    const auto pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(detuneOffset);
    for(int i=0;i<16;i+=4){
        auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        if(detuneOffset!=0.)step=_mm256_mul_pd(step,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i))));
        auto phase=_mm256_add_pd(_mm256_loadu_pd(phases+i),step);
        phase=_mm256_sub_pd(phase,_mm256_and_pd(_mm256_cmp_pd(phase,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);
        int j=provenTier;
        if(j<0){
            alignas(32) double increments[4];_mm256_store_pd(increments,step);
            const auto bounds=std::minmax_element(increments,increments+4);
            const auto low=band(*bounds.first),high=band(*bounds.second);
            if(low.lower!=high.lower){
                for(int lane=0;lane<4;++lane){
                    const int tap=i+lane;
                    const float val=frameSample(bank,phases[tap],increments[lane],scan);
                    const float weighted=val*(level*weights[tap]);
                    raw+=weighted;side+=weighted*width*stereo[tap];
                }
                continue;
            }
            j=low.lower;
        }
        const auto mix=j==15?_mm_setzero_ps():_mm256_cvtpd_ps(_mm256_mul_pd(_mm256_max_pd(_mm256_setzero_pd(),_mm256_sub_pd(step,_mm256_set1_pd(layout.starts[j]))),_mm256_set1_pd(layout.invRanges[j])));
        const bool blend=j<15&&_mm_movemask_ps(_mm_cmpeq_ps(mix,_mm_setzero_ps()))!=15;
        const auto first=prepare4(layout.lengths[j],phase);
        const auto second=blend&&layout.lengths[j]!=layout.lengths[j+1]?prepare4(layout.lengths[j+1],phase):first;
        auto val=band4(ptr,j,first,second,mix,blend);
        if(fm!=0.f){auto other=band4(ptr+layout.stride,j,first,second,mix,blend);val=_mm_add_ps(val,_mm_mul_ps(_mm_set1_ps(fm),_mm_sub_ps(other,val)));}
        const auto weighted=_mm_mul_ps(val,_mm_mul_ps(_mm_set1_ps(level),_mm_loadu_ps(weights+i)));
        const auto sided=_mm_mul_ps(_mm_mul_ps(weighted,_mm_set1_ps(width)),_mm_loadu_ps(stereo+i));
        alignas(16) float mids[4],sides[4];_mm_store_ps(mids,weighted);_mm_store_ps(sides,sided);
        for(int lane=0;lane<4;++lane){raw+=mids[lane];side+=sides[lane];}
    }
}
}
#endif
