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
COMPACT_AVX2 inline Phase4 prepareVariable4(__m256d size,__m256d phase) noexcept {
    Phase4 p;
    const auto x=_mm256_mul_pd(phase,size);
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
COMPACT_AVX2 inline Phase4 prepare4(int size,__m256d phase) noexcept {return prepareVariable4(_mm256_set1_pd(size),phase);}
COMPACT_AVX2 inline __m128 values4(const float* const* table,const Phase4& p) noexcept {
    // Four contiguous original float quartets, last two samples via safe
    // adjacent pair loads. Five original guards suffice; never load 7/8.
    const auto* idx=p.index;
    auto a=_mm_loadu_ps(table[0]+idx[0]),b=_mm_loadu_ps(table[1]+idx[1]),c=_mm_loadu_ps(table[2]+idx[2]),d=_mm_loadu_ps(table[3]+idx[3]);
    _MM_TRANSPOSE4_PS(a,b,c,d);
    long long e0,e1,e2,e3;
    std::memcpy(&e0,table[0]+idx[0]+4,sizeof(e0));std::memcpy(&e1,table[1]+idx[1]+4,sizeof(e1));
    std::memcpy(&e2,table[2]+idx[2]+4,sizeof(e2));std::memcpy(&e3,table[3]+idx[3]+4,sizeof(e3));
    const auto lo=_mm_castsi128_ps(_mm_set_epi64x(e1,e0)),hi=_mm_castsi128_ps(_mm_set_epi64x(e3,e2));
    const auto e=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0)),f=_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1));
    const auto even=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_add_ps(c,d),p.k0),_mm_mul_ps(_mm_add_ps(b,e),p.k1)),_mm_mul_ps(_mm_add_ps(a,f),p.k2));
    const auto odd=_mm_add_ps(_mm_add_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(d,c),_mm_set1_ps(2.f)),p.k0),_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(e,b),_mm_set1_ps(2.f/3.f)),p.k1)),_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(f,a),_mm_set1_ps(.4f)),p.k2));
    return _mm_mul_ps(_mm_set1_ps(.5f),_mm_add_ps(even,_mm_mul_ps(p.t,odd)));
}
COMPACT_AVX2 inline __m128 value4(const float* table,const Phase4& p) noexcept {
    const float* ptr[4]{table,table,table,table};return values4(ptr,p);
}
COMPACT_AVX2 inline __m128 mixed4(const float* ptr,const Phase4& first,const Phase4& second,const int* j,const int* k,__m128 mix,bool blend) noexcept {
    const float* a[4],*b[4];for(int i=0;i<4;++i){a[i]=ptr+layout.offsets[j[i]];b[i]=ptr+layout.offsets[k[i]];}
    const auto x=values4(a,first);
    if(!blend)return x;
    const auto y=values4(b,second);
    return _mm_blendv_ps(_mm_add_ps(x,_mm_mul_ps(mix,_mm_sub_ps(y,x))),x,_mm_cmpeq_ps(mix,_mm_setzero_ps()));
}
COMPACT_AVX2 inline __m128 band4(const float* ptr,int j,const Phase4& first,const Phase4& second,__m128 mix,bool blend) noexcept {
    auto a=value4(ptr+layout.offsets[j],first);
    if(!blend)return a;
    auto b=value4(ptr+layout.offsets[j+1],second);
    return _mm_blendv_ps(_mm_add_ps(a,_mm_mul_ps(mix,_mm_sub_ps(b,a))),a,_mm_cmpeq_ps(mix,_mm_setzero_ps()));
}

COMPACT_AVX2 inline __m128 mix4(__m256d st,int j) noexcept {return _mm256_cvtpd_ps(_mm256_mul_pd(_mm256_max_pd(_mm256_setzero_pd(),_mm256_sub_pd(st,_mm256_set1_pd(layout.starts[j]))),_mm256_set1_pd(layout.invRanges[j])));}
struct Phase8{alignas(32) int index[8];__m256 t,k0,k1,k2;};
COMPACT_AVX2 inline __m256 merge4(__m128 a,__m128 b) noexcept {return _mm256_insertf128_ps(_mm256_castps128_ps256(a),b,1);}
COMPACT_AVX2 inline Phase8 prepare8(int size,__m256d phase0,__m256d phase1) noexcept {
    Phase8 p; const auto size4=_mm256_set1_pd(size);
    const auto x0=_mm256_mul_pd(phase0,size4),x1=_mm256_mul_pd(phase1,size4);
    const auto i0=_mm256_cvttpd_epi32(x0),i1=_mm256_cvttpd_epi32(x1);
    _mm_store_si128(reinterpret_cast<__m128i*>(p.index),i0); _mm_store_si128(reinterpret_cast<__m128i*>(p.index+4),i1);
    p.t=_mm256_sub_ps(merge4(_mm256_cvtpd_ps(_mm256_sub_pd(x0,_mm256_cvtepi32_pd(i0))),_mm256_cvtpd_ps(_mm256_sub_pd(x1,_mm256_cvtepi32_pd(i1)))),_mm256_set1_ps(.5f));
    const auto z=_mm256_mul_ps(p.t,p.t),z025=_mm256_sub_ps(z,_mm256_set1_ps(.25f)),z225=_mm256_sub_ps(z,_mm256_set1_ps(2.25f)),z625=_mm256_sub_ps(z,_mm256_set1_ps(6.25f));
    p.k0=_mm256_mul_ps(_mm256_mul_ps(z225,z625),_mm256_set1_ps(1.f/12.f));
    p.k1=_mm256_mul_ps(_mm256_mul_ps(_mm256_xor_ps(z025,_mm256_set1_ps(-0.f)),z625),_mm256_set1_ps(1.f/8.f));
    p.k2=_mm256_mul_ps(_mm256_mul_ps(z025,z225),_mm256_set1_ps(1.f/24.f));
    return p;
}
COMPACT_AVX2 inline __m256 value8(const float* table,const Phase8& p) noexcept {
    const auto* idx=p.index;
    auto a=_mm_loadu_ps(table+idx[0]),b=_mm_loadu_ps(table+idx[1]),c=_mm_loadu_ps(table+idx[2]),d=_mm_loadu_ps(table+idx[3]);
    auto A=_mm_loadu_ps(table+idx[4]),B=_mm_loadu_ps(table+idx[5]),C=_mm_loadu_ps(table+idx[6]),D=_mm_loadu_ps(table+idx[7]);
    _MM_TRANSPOSE4_PS(a,b,c,d);_MM_TRANSPOSE4_PS(A,B,C,D);
    long long e0,e1,e2,e3,e4,e5,e6,e7;
    std::memcpy(&e0,table+idx[0]+4,8);std::memcpy(&e1,table+idx[1]+4,8);std::memcpy(&e2,table+idx[2]+4,8);std::memcpy(&e3,table+idx[3]+4,8);
    std::memcpy(&e4,table+idx[4]+4,8);std::memcpy(&e5,table+idx[5]+4,8);std::memcpy(&e6,table+idx[6]+4,8);std::memcpy(&e7,table+idx[7]+4,8);
    const auto lo=_mm_castsi128_ps(_mm_set_epi64x(e1,e0)),hi=_mm_castsi128_ps(_mm_set_epi64x(e3,e2));
    const auto LO=_mm_castsi128_ps(_mm_set_epi64x(e5,e4)),HI=_mm_castsi128_ps(_mm_set_epi64x(e7,e6));
    const auto e=merge4(_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0)),_mm_shuffle_ps(LO,HI,_MM_SHUFFLE(2,0,2,0)));
    const auto f=merge4(_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1)),_mm_shuffle_ps(LO,HI,_MM_SHUFFLE(3,1,3,1)));
    const auto aa=merge4(a,A),bb=merge4(b,B),cc=merge4(c,C),dd=merge4(d,D);
    const auto even=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(_mm256_add_ps(cc,dd),p.k0),_mm256_mul_ps(_mm256_add_ps(bb,e),p.k1)),_mm256_mul_ps(_mm256_add_ps(aa,f),p.k2));
    const auto odd=_mm256_add_ps(_mm256_add_ps(_mm256_mul_ps(_mm256_mul_ps(_mm256_sub_ps(dd,cc),_mm256_set1_ps(2.f)),p.k0),_mm256_mul_ps(_mm256_mul_ps(_mm256_sub_ps(e,bb),_mm256_set1_ps(2.f/3.f)),p.k1)),_mm256_mul_ps(_mm256_mul_ps(_mm256_sub_ps(f,aa),_mm256_set1_ps(.4f)),p.k2));
    return _mm256_mul_ps(_mm256_set1_ps(.5f),_mm256_add_ps(even,_mm256_mul_ps(p.t,odd)));
}
COMPACT_AVX2 inline __m256 band8(const float* ptr,int j,const Phase8& first,const Phase8& second,__m256 mix,bool blend) noexcept {
    auto a=value8(ptr+layout.offsets[j],first);
    if(!blend)return a;
    auto b=value8(ptr+layout.offsets[j+1],second);
    return _mm256_blendv_ps(_mm256_add_ps(a,_mm256_mul_ps(mix,_mm256_sub_ps(b,a))),a,_mm256_cmp_ps(mix,_mm256_setzero_ps(),_CMP_EQ_OQ));
}
struct Direct8{alignas(32) int index[8];__m256 a,b,c,d,e,f;};
COMPACT_AVX2 inline Direct8 prepareDirect(int size,__m256d q0,__m256d q1) noexcept {
  const auto p=prepare8(size,q0,q1);
  Direct8 r;std::memcpy(r.index,p.index,sizeof(r.index));
  const auto one=_mm256_set1_ps(1.f);
  const auto s=_mm256_mul_ps(p.t,_mm256_set1_ps(2.f));
  const auto t=_mm256_mul_ps(p.t,_mm256_set1_ps(2.f/3.f));
  const auto u=_mm256_mul_ps(p.t,_mm256_set1_ps(.4f));
  const auto h0=_mm256_mul_ps(p.k0,_mm256_set1_ps(.5f));
  const auto h1=_mm256_mul_ps(p.k1,_mm256_set1_ps(.5f));
  const auto h2=_mm256_mul_ps(p.k2,_mm256_set1_ps(.5f));
  r.a=_mm256_mul_ps(h2,_mm256_sub_ps(one,u));r.f=_mm256_mul_ps(h2,_mm256_add_ps(one,u));
  r.b=_mm256_mul_ps(h1,_mm256_sub_ps(one,t));r.e=_mm256_mul_ps(h1,_mm256_add_ps(one,t));
  r.c=_mm256_mul_ps(h0,_mm256_sub_ps(one,s));r.d=_mm256_mul_ps(h0,_mm256_add_ps(one,s));
  return r;
}
COMPACT_AVX2 inline __m256 directValue8(const float* table,const Direct8& p) noexcept {
    const auto* idx=p.index;
    auto a=_mm_loadu_ps(table+idx[0]),b=_mm_loadu_ps(table+idx[1]),c=_mm_loadu_ps(table+idx[2]),d=_mm_loadu_ps(table+idx[3]);
    auto A=_mm_loadu_ps(table+idx[4]),B=_mm_loadu_ps(table+idx[5]),C=_mm_loadu_ps(table+idx[6]),D=_mm_loadu_ps(table+idx[7]);
    _MM_TRANSPOSE4_PS(a,b,c,d);_MM_TRANSPOSE4_PS(A,B,C,D);
    long long e0,e1,e2,e3,e4,e5,e6,e7;
    std::memcpy(&e0,table+idx[0]+4,8);std::memcpy(&e1,table+idx[1]+4,8);std::memcpy(&e2,table+idx[2]+4,8);std::memcpy(&e3,table+idx[3]+4,8);
    std::memcpy(&e4,table+idx[4]+4,8);std::memcpy(&e5,table+idx[5]+4,8);std::memcpy(&e6,table+idx[6]+4,8);std::memcpy(&e7,table+idx[7]+4,8);
    const auto lo=_mm_castsi128_ps(_mm_set_epi64x(e1,e0)),hi=_mm_castsi128_ps(_mm_set_epi64x(e3,e2));
    const auto LO=_mm_castsi128_ps(_mm_set_epi64x(e5,e4)),HI=_mm_castsi128_ps(_mm_set_epi64x(e7,e6));
    const auto e=merge4(_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(2,0,2,0)),_mm_shuffle_ps(LO,HI,_MM_SHUFFLE(2,0,2,0)));
    const auto f=merge4(_mm_shuffle_ps(lo,hi,_MM_SHUFFLE(3,1,3,1)),_mm_shuffle_ps(LO,HI,_MM_SHUFFLE(3,1,3,1)));
    const auto aa=merge4(a,A),bb=merge4(b,B),cc=merge4(c,C),dd=merge4(d,D);
    // Same six-point polynomial, distributing coefficients before samples.
    auto x=_mm256_add_ps(_mm256_mul_ps(aa,p.a),_mm256_mul_ps(bb,p.b));
    auto y=_mm256_add_ps(_mm256_mul_ps(cc,p.c),_mm256_mul_ps(dd,p.d));
    auto z=_mm256_add_ps(_mm256_mul_ps(e,p.e),_mm256_mul_ps(f,p.f));
    return _mm256_add_ps(_mm256_add_ps(x,y),z);
}
COMPACT_AVX2 inline __m256 directBand8(const float* ptr,int j,const Direct8& first,const Direct8& second,__m256 mix,bool blend) noexcept {
    auto a=directValue8(ptr+layout.offsets[j],first);
    if(!blend)return a;
    auto b=directValue8(ptr+layout.offsets[j+1],second);
    return _mm256_blendv_ps(_mm256_add_ps(a,_mm256_mul_ps(mix,_mm256_sub_ps(b,a))),a,_mm256_cmp_ps(mix,_mm256_setzero_ps(),_CMP_EQ_OQ));
}
}
COMPACT_AVX2 void renderPositiveStack16Avx2(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed) noexcept {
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
                if(!mixed){
                    for(int lane=0;lane<4;++lane){
                        const int tap=i+lane;
                        const float val=frameSample(bank,phases[tap],increments[lane],scan);
                        const float weighted=val*(level*weights[tap]);
                        raw+=weighted;side+=weighted*width*stereo[tap];
                    }
                    continue;
                }
                // Mixed-band lane bounds already proven by caller. Compute
                // each exact tier once, retaining individual sizes, phases,
                // interpolation fractions and the original summation order.
                int tiers[4],next[4];double sizes[4],sizes2[4];float mixes[4];
                bool blend=false,differentSize=false;
                for(int lane=0;lane<4;++lane){
                    const auto u=increments[lane];
                    const auto t=high.lower==low.lower+1?
                        ([&]{const int j=u<layout.ends[low.lower]?low.lower:high.lower;
                            return Band{j,j==15||u<=layout.starts[j]?0.f:float((u-layout.starts[j])*layout.invRanges[j])};})()
                        :band(u);
                    tiers[lane]=t.lower;mixes[lane]=t.mix;
                    next[lane]=t.mix!=0.f?t.lower+1:t.lower;
                    sizes[lane]=layout.lengths[t.lower];sizes2[lane]=layout.lengths[next[lane]];
                    blend|=t.mix!=0.f;differentSize|=sizes[lane]!=sizes2[lane];
                }
                const auto mix=_mm_loadu_ps(mixes);
                const auto first=prepareVariable4(_mm256_loadu_pd(sizes),phase);
                const auto second=differentSize?prepareVariable4(_mm256_loadu_pd(sizes2),phase):first;
                auto val=mixed4(ptr,first,second,tiers,next,mix,blend);
                if(fm!=0.f){auto other=mixed4(ptr+layout.stride,first,second,tiers,next,mix,blend);val=_mm_add_ps(val,_mm_mul_ps(_mm_set1_ps(fm),_mm_sub_ps(other,val)));}
                const auto weighted=_mm_mul_ps(val,_mm_mul_ps(_mm_set1_ps(level),_mm_loadu_ps(weights+i)));
                const auto sided=_mm_mul_ps(_mm_mul_ps(weighted,_mm_set1_ps(width)),_mm_loadu_ps(stereo+i));
                alignas(16) float mids[4],sides[4];_mm_store_ps(mids,weighted);_mm_store_ps(sides,sided);
                for(int lane=0;lane<4;++lane){raw+=mids[lane];side+=sides[lane];}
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
COMPACT_AVX2 void renderWide(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed) noexcept {

    if(provenTier<0){renderPositiveStack16Avx2(bank,phases,rates,spread,weights,stereo,pitch,detuneOffset,provenTier,scan,level,width,raw,side,mixed);return;}
    const int j=provenTier;
    const float fp=scan*16.f;const int frame=int(fp)<15?int(fp):15;const float fm=fp-frame;
    const auto* ptr=bank+frame*layout.stride;
    const auto one=_mm256_set1_pd(1.),pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(detuneOffset);
    for(int i=0;i<16;i+=8){
        auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        auto step1=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4));
        if(detuneOffset!=0.){
          step=_mm256_mul_pd(step,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i))));
          step1=_mm256_mul_pd(step1,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i+4))));
        }
        auto phase=_mm256_add_pd(_mm256_loadu_pd(phases+i),step),phase1=_mm256_add_pd(_mm256_loadu_pd(phases+i+4),step1);
        phase=_mm256_sub_pd(phase,_mm256_and_pd(_mm256_cmp_pd(phase,one,_CMP_GE_OQ),one));
        phase1=_mm256_sub_pd(phase1,_mm256_and_pd(_mm256_cmp_pd(phase1,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);_mm256_storeu_pd(phases+i+4,phase1);
        const auto mix=j==15?_mm256_setzero_ps():merge4(mix4(step,j),mix4(step1,j));
        const bool blend=j<15&&_mm256_movemask_ps(_mm256_cmp_ps(mix,_mm256_setzero_ps(),_CMP_EQ_OQ))!=255;
        const auto first=prepare8(layout.lengths[j],phase,phase1);
        const auto second=blend&&layout.lengths[j]!=layout.lengths[j+1]?prepare8(layout.lengths[j+1],phase,phase1):first;
        auto val=band8(ptr,j,first,second,mix,blend);
        if(fm!=0.f){auto other=band8(ptr+layout.stride,j,first,second,mix,blend);val=_mm256_add_ps(val,_mm256_mul_ps(_mm256_set1_ps(fm),_mm256_sub_ps(other,val)));}
        const auto weighted=_mm256_mul_ps(val,_mm256_mul_ps(_mm256_set1_ps(level),_mm256_loadu_ps(weights+i)));
        const auto sided=_mm256_mul_ps(_mm256_mul_ps(weighted,_mm256_set1_ps(width)),_mm256_loadu_ps(stereo+i));
        alignas(32) float mids[8],sides[8];_mm256_store_ps(mids,weighted);_mm256_store_ps(sides,sided);
        for(int lane=0;lane<8;++lane){raw+=mids[lane];side+=sides[lane];}
    }
}
COMPACT_AVX2 void renderDirect(const float* bank,double* phases,const double* rates,const double* spread,
    const float* weights,const float* stereo,double pitch,double detuneOffset,int provenTier,float scan,
    float level,float width,float& raw,float& side,bool mixed) noexcept {

    if(provenTier<0){renderPositiveStack16Avx2(bank,phases,rates,spread,weights,stereo,pitch,detuneOffset,provenTier,scan,level,width,raw,side,mixed);return;}
    const int j=provenTier;
    const float fp=scan*16.f;const int frame=int(fp)<15?int(fp):15;const float fm=fp-frame;
    const auto* ptr=bank+frame*layout.stride;
    const auto one=_mm256_set1_pd(1.),pitch4=_mm256_set1_pd(pitch),off4=_mm256_set1_pd(detuneOffset);
    for(int i=0;i<16;i+=8){
        auto step=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i));
        auto step1=_mm256_mul_pd(pitch4,_mm256_loadu_pd(rates+i+4));
        if(detuneOffset!=0.){
          step=_mm256_mul_pd(step,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i))));
          step1=_mm256_mul_pd(step1,_mm256_add_pd(one,_mm256_mul_pd(off4,_mm256_loadu_pd(spread+i+4))));
        }
        auto phase=_mm256_add_pd(_mm256_loadu_pd(phases+i),step),phase1=_mm256_add_pd(_mm256_loadu_pd(phases+i+4),step1);
        phase=_mm256_sub_pd(phase,_mm256_and_pd(_mm256_cmp_pd(phase,one,_CMP_GE_OQ),one));
        phase1=_mm256_sub_pd(phase1,_mm256_and_pd(_mm256_cmp_pd(phase1,one,_CMP_GE_OQ),one));
        _mm256_storeu_pd(phases+i,phase);_mm256_storeu_pd(phases+i+4,phase1);
        const auto mix=j==15?_mm256_setzero_ps():merge4(mix4(step,j),mix4(step1,j));
        const bool blend=j<15&&_mm256_movemask_ps(_mm256_cmp_ps(mix,_mm256_setzero_ps(),_CMP_EQ_OQ))!=255;
        const auto first=prepareDirect(layout.lengths[j],phase,phase1);
        const auto second=blend&&layout.lengths[j]!=layout.lengths[j+1]?prepareDirect(layout.lengths[j+1],phase,phase1):first;
        auto val=directBand8(ptr,j,first,second,mix,blend);
        if(fm!=0.f){auto other=directBand8(ptr+layout.stride,j,first,second,mix,blend);val=_mm256_add_ps(val,_mm256_mul_ps(_mm256_set1_ps(fm),_mm256_sub_ps(other,val)));}
        const auto weighted=_mm256_mul_ps(val,_mm256_mul_ps(_mm256_set1_ps(level),_mm256_loadu_ps(weights+i)));
        const auto sided=_mm256_mul_ps(_mm256_mul_ps(weighted,_mm256_set1_ps(width)),_mm256_loadu_ps(stereo+i));
        alignas(32) float mids[8],sides[8];_mm256_store_ps(mids,weighted);_mm256_store_ps(sides,sided);
        for(int lane=0;lane<8;++lane){raw+=mids[lane];side+=sides[lane];}
    }
}

}
#endif
