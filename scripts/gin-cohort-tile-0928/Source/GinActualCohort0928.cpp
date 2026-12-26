#include "GinActualCohort0928.h"
#include "GinActualMathAvx20928.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
namespace infinity::gin0928 {
void boundedTanhEight(const math::TanhTable& table,const float* x,float* y) noexcept {
    _mm256_storeu_ps(y,math::tanh8(_mm256_loadu_ps(x),table));
}

namespace {
inline __m256d d(double x)noexcept{return _mm256_set1_pd(x);}
inline __m256 f(float x)noexcept{return _mm256_set1_ps(x);}
inline __m256d add(__m256d a,__m256d b)noexcept{return _mm256_add_pd(a,b);}
inline __m256d mul(__m256d a,__m256d b)noexcept{return _mm256_mul_pd(a,b);}
inline __m256d transpose4(__m256d a,__m256d b,__m256d c,__m256d e,int t)noexcept{
    const auto lo=(t&1)?_mm256_unpackhi_pd(a,b):_mm256_unpacklo_pd(a,b);
    const auto hi=(t&1)?_mm256_unpackhi_pd(c,e):_mm256_unpacklo_pd(c,e);
    return t&2?_mm256_permute2f128_pd(lo,hi,0x31):_mm256_permute2f128_pd(lo,hi,0x20);
}
// Load/store the 8x8 phase matrix using four 4x4 transposes. Avoid hardware
// gathers across disjoint phase subobjects and any retained ownership.
inline void gatherPhase(CohortLane* lane,double (&p)[8][8],int count)noexcept{
    for(int notes=0;notes<8;notes+=4)for(int taps=0;taps+4<=count;taps+=4){
        const auto a=_mm256_loadu_pd(lane[notes].phase+taps);
        const auto b=_mm256_loadu_pd(lane[notes+1].phase+taps);
        const auto c=_mm256_loadu_pd(lane[notes+2].phase+taps);
        const auto e=_mm256_loadu_pd(lane[notes+3].phase+taps);
        for(int t=0;t<4;++t)_mm256_store_pd(p[taps+t]+notes,transpose4(a,b,c,e,t));
    }
    for(int t=count-count%4;t<count;++t)for(int n=0;n<8;++n)p[t][n]=lane[n].phase[t];
}
inline void scatterPhase(CohortLane* lane,const double (&p)[8][8],int count)noexcept{
    for(int notes=0;notes<8;notes+=4)for(int taps=0;taps+4<=count;taps+=4){
        const auto a=_mm256_load_pd(p[taps]+notes);
        const auto b=_mm256_load_pd(p[taps+1]+notes);
        const auto c=_mm256_load_pd(p[taps+2]+notes);
        const auto e=_mm256_load_pd(p[taps+3]+notes);
        for(int n=0;n<4;++n)_mm256_storeu_pd(lane[notes+n].phase+taps,transpose4(a,b,c,e,n));
    }
    for(int t=count-count%4;t<count;++t)for(int n=0;n<8;++n)lane[n].phase[t]=p[t][n];
}
}
static bool noteKernel(const Bank& bank,const double* ratios,CohortLane* lane,bool bounded,TilePhase* tile)noexcept{
    alignas(32) double rates[8],spreads[8],delta[8][8],localPhase[8][8],fastest[8];
    alignas(32) float gains[8],widths[8],blend[8],mid[8],side[8];
    alignas(32) int first[8],next[8];
    const int count=lane[0].in.count;
    if(count<1||count>maxTaps||(tile&&tile->count&&tile->count!=count))return false;
    for(int n=0;n<8;++n){
        const auto& x=lane[n].in;
        if(x.count!=count||x.shape<0||x.shape>=shapes||!lane[n].phase||!lane[n].hint)return false;
        rates[n]=x.baseRate;spreads[n]=x.localSpread;gains[n]=x.gain;widths[n]=x.width;
    }
    const auto rateA=_mm256_load_pd(rates),rateB=_mm256_load_pd(rates+4);
    const auto spreadA=_mm256_load_pd(spreads),spreadB=_mm256_load_pd(spreads+4);
    auto maxA=d(0),maxB=d(0);
    const auto one=d(1),zero=d(0),nyquist=d(.5);
    auto okay=[&](auto v){return _mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(v,zero,_CMP_GE_OQ),_mm256_cmp_pd(v,nyquist,_CMP_LT_OQ)))==15;};
    for(int t=0;t<count;++t){
        const auto x=d(count==1?0.:2.*t/(count-1)-1.),r=d(ratios[t]);
        const auto da=mul(mul(rateA,r),add(one,mul(spreadA,x)));
        const auto db=mul(mul(rateB,r),add(one,mul(spreadB,x)));
        if(!okay(da)||!okay(db))return false; // whole group unchanged
        _mm256_store_pd(delta[t],da);_mm256_store_pd(delta[t]+4,db);
        maxA=_mm256_max_pd(maxA,da);maxB=_mm256_max_pd(maxB,db);
    }
    _mm256_store_pd(fastest,maxA);_mm256_store_pd(fastest+4,maxB);
    for(int n=0;n<8;++n){
        const int shape=lane[n].in.shape;
        const auto frame=bank.read(shape,fastest[n],*lane[n].hint);
        const int band=*lane[n].hint;
        first[n]=Bank::offset(shape,band);
        next[n]=Bank::offset(shape,std::min(band+1,bands-1));
        blend[n]=frame.fraction;
    }
    // Explicit pointer-to-whole-array selection avoids MSVC's conditional
    // array operand decay. Both storages retain identical type and alignment.
    double (*const phaseStorage)[8][8]=tile?&tile->phase:&localPhase;
    double (&phase)[8][8]=*phaseStorage;
    if(!tile||!tile->count){gatherPhase(lane,phase,count);if(tile)tile->count=count;}
    const auto firstV=_mm256_load_si256(reinterpret_cast<const __m256i*>(first));
    const auto nextV=_mm256_load_si256(reinterpret_cast<const __m256i*>(next));
    const auto mix=_mm256_load_ps(blend),gain=_mm256_load_ps(gains),width=_mm256_load_ps(widths);
    const auto step=count==1?f(0):_mm256_div_ps(_mm256_mul_ps(width,f(2)),f(float(count-1)));
    const auto negWidth=_mm256_xor_ps(width,f(-0.f));
    const auto norm=f(float(std::sqrt(count))),inv=f(1.f/float(std::sqrt(count)));
    const auto normGain=_mm256_mul_ps(gain,inv);
    auto l=f(0),r=f(0);
    for(int t=0;t<count;++t){
        auto a=_mm256_load_pd(phase[t]),b=_mm256_load_pd(phase[t]+4);
        auto pos=_mm256_castps128_ps256(_mm256_cvtpd_ps(a));pos=_mm256_insertf128_ps(pos,_mm256_cvtpd_ps(b),1);
        pos=_mm256_mul_ps(_mm256_min_ps(pos,f(1.f-std::numeric_limits<float>::epsilon())),f(tableSize));
        const auto i=_mm256_cvttps_epi32(pos);
        const auto frac=_mm256_sub_ps(pos,_mm256_cvtepi32_ps(i)),w=_mm256_sub_ps(f(1),frac);
        auto read=[&](auto base){
            const auto idx=_mm256_add_epi32(base,i);
            return _mm256_add_ps(_mm256_mul_ps(_mm256_i32gather_ps(bank.gatherBase(),idx,4),w),
                _mm256_mul_ps(_mm256_i32gather_ps(bank.gatherBase(),_mm256_add_epi32(idx,_mm256_set1_epi32(1)),4),frac));
        };
        const auto x=read(firstV),y=read(nextV);
        const auto signal=_mm256_add_ps(x,_mm256_mul_ps(_mm256_sub_ps(y,x),mix));
        a=add(a,_mm256_load_pd(delta[t]));b=add(b,_mm256_load_pd(delta[t]+4));
        a=_mm256_sub_pd(a,_mm256_and_pd(one,_mm256_cmp_pd(a,one,_CMP_GE_OQ)));
        b=_mm256_sub_pd(b,_mm256_and_pd(one,_mm256_cmp_pd(b,one,_CMP_GE_OQ)));
        _mm256_store_pd(phase[t],a);_mm256_store_pd(phase[t]+4,b);
        const auto pan=count==1?f(0):_mm256_max_ps(f(-1),_mm256_min_ps(f(1),_mm256_add_ps(negWidth,_mm256_mul_ps(step,f(float(t))))));
        // Exact reference retains original division/order. The bounded arm
        // makes only the explicit gain reassociation, never skips a tap.
        const auto wl=_mm256_sub_ps(f(1),pan),wr=_mm256_add_ps(f(1),pan);
        const auto lg=bounded?_mm256_mul_ps(normGain,wl):_mm256_div_ps(_mm256_mul_ps(gain,wl),norm);
        const auto rg=bounded?_mm256_mul_ps(normGain,wr):_mm256_div_ps(_mm256_mul_ps(gain,wr),norm);
        l=_mm256_add_ps(l,_mm256_mul_ps(signal,lg));r=_mm256_add_ps(r,_mm256_mul_ps(signal,rg));
    }
    if(!tile)scatterPhase(lane,phase,count);
    _mm256_store_ps(mid,_mm256_mul_ps(f(.5),_mm256_add_ps(l,r)));
    _mm256_store_ps(side,_mm256_mul_ps(f(.5),_mm256_sub_ps(l,r)));
    for(int n=0;n<8;++n){lane[n].mid=mid[n];lane[n].side=side[n];}
    return true;
}
bool eightNotes(const Bank& bank,const double* ratios,CohortLane* lane,bool bounded)noexcept{
    return noteKernel(bank,ratios,lane,bounded,nullptr);
}
bool eightNotesTile(const Bank& bank,const double* ratios,CohortLane* lane,bool bounded,TilePhase& tile)noexcept{
    return noteKernel(bank,ratios,lane,bounded,&tile);
}
void flushTilePhase(TilePhase& tile,CohortLane* lane)noexcept{
    if(tile.count){scatterPhase(lane,tile.phase,tile.count);tile.count=0;}
}
}
#endif
