#include "WarpProbe.h"
#include "CleanWarpSaw.h"
#include <cstdlib>
#include <cstdio>
#if defined(_M_X64) || defined(__x86_64__)
#include "WarpVector.h"
#endif
namespace warpprobe {
static bool active=false,count=false;
static unsigned long long scalarCalls[2]{},vectorCalls[2]{};
static const warpstudy::Ramp& ramp(){static const warpstudy::Ramp r(infinity::nativeedge::table(true));return r;}
#if defined(_M_X64) || defined(__x86_64__)
static const warpvector::Table& vectorTable(){static const warpvector::Table t(infinity::nativeedge::table(true),ramp());return t;}
#endif
void prepare(bool avx){
    active=std::getenv("INFINITY_CLEAN_WARP_PROBE")!=nullptr;
    if(!active)return;
    (void)ramp();
#if defined(_M_X64) || defined(__x86_64__)
    if(avx)(void)vectorTable();
#endif
    count=std::getenv("INFINITY_COUNT_CLEAN_WARP_PROBE")!=nullptr;
}
bool enabled() noexcept{return active;}
void resetCounts() noexcept{scalarCalls[0]=scalarCalls[1]=vectorCalls[0]=vectorCalls[1]=0;}
void reportCounts(int scenario) noexcept {
    if(count)std::printf("CLEAN_WARP_ROUTE_COUNTS,%d,%llu,%llu,%llu,%llu\n",scenario,scalarCalls[0],scalarCalls[1],vectorCalls[0],vectorCalls[1]);
}
float sample(int mode,float amount,double phase,double step) noexcept {
    if(count)++scalarCalls[mode==3];
    return warpstudy::Shape::prepare(mode,amount).at(ramp(),infinity::nativeedge::table(true),infinity::nativeedge::wrap(phase),std::abs(step));
}
void render(double*ph,const double*ratios,const double*spreads,const float*w,const float*st,double rate,double detune,int mode,float amount,float level,float width,float&mid,float&side) noexcept {
#if defined(_M_X64) || defined(__x86_64__)
    if(count)++vectorCalls[mode==3];
    const auto shape=warpstudy::Shape::prepare(mode,amount);
    for(int i=0;i<16;i+=4){
        auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
        auto p=_mm256_add_pd(_mm256_loadu_pd(ph+i),step);
        p=_mm256_sub_pd(p,_mm256_and_pd(_mm256_cmp_pd(p,_mm256_set1_pd(1.),_CMP_GE_OQ),_mm256_set1_pd(1.)));
        _mm256_storeu_pd(ph+i,p);alignas(16)float x[4];_mm_store_ps(x,warpvector::wave4(vectorTable(),shape,p,step));
        for(int k=0;k<4;++k){const float gain=level*w[i+k];mid+=x[k]*gain;side+=x[k]*gain*width*st[i+k];}
    }
#else
    for(int i=0;i<16;++i){double step=rate*ratios[i]*(1.+detune*spreads[i]);auto& p=ph[i];p=infinity::nativeedge::wrap(p+step);float x=sample(mode,amount,p,step),gain=level*w[i];mid+=x*gain;side+=x*gain*width*st[i];}
#endif
}
}
