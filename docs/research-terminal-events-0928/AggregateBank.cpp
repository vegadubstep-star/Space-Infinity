#include "AggregateBank.h"
#include "Aggregate.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace warpstudy {
namespace {
const auto& bankRamp(){static const Ramp r(infinity::nativeedge::table(true));return r;}
const auto& eventTables(){static const aggregate::Tables t(infinity::nativeedge::table(true),bankRamp());return t;}
const auto& packedTable(){static const warpopt::Table t(infinity::nativeedge::table(true),bankRamp());return t;}
[[noreturn]] void fail(const char* why) noexcept {std::fprintf(stderr,"QA aggregate dependency failed: %s\n",why);std::fflush(stderr);std::abort();}
inline bool wrapValid(double p){return p>=0&&p<1;}
}
void AggregateBank::prepare(bool active,bool useCandidate,bool countRoutes){
    // Called before callbacks. No lazy table initialization inside the callback.
    enabled=active;candidate=useCandidate;count=countRoutes;frame=0;
    for(auto& per:states)for(auto& s:per)s=Slot{};geometry={};calls={};starts={};steals={};wraps={};splits={};backwards={};phaseChecks={};startup={};retirements={};
    if(enabled){(void)packedTable();if(candidate)(void)eventTables();}
}
void AggregateBank::configureGeometry(int osc,int total,const float*w,const float*st){
    if(!enabled)return;
    if(osc<0||osc>=2||total!=16)fail("unsupported geometry");
    auto& g=geometry[size_t(osc)];
    if(g.valid){
        if(!std::equal(g.weight.begin(),g.weight.end(),w)||!std::equal(g.stereo.begin(),g.stereo.end(),st))
            fail("weights or stereo geometry changed");
        return;
    }
    for(int i=0;i<16;++i)if(!(w[i]>0)||!std::isfinite(st[i]))fail("nonpositive weight or nonfinite stereo");
    std::copy_n(w,16,g.weight.begin());std::copy_n(st,16,g.stereo.begin());g.valid=true;
}
void AggregateBank::retire(int slot) noexcept{
    if(!enabled)return;
    for(int o=0;o<2;++o){auto& s=states[size_t(slot)][size_t(o)];if(s.live){
        if(count)++retirements[size_t(o)];s.live=false;
    }}
}
void AggregateBank::render(int slot,int osc,uint64_t age,double*ph,const double*ratios,const double*spreads,
    double rate,double detune,int mode,float amount,float gain,float width,float&mid,float&side) noexcept {
    if(!enabled||slot<0||slot>=slots||osc<0||osc>=2||(mode!=2&&mode!=3)||!geometry[size_t(osc)].valid)fail("unexpected routing");
    auto& s=states[size_t(slot)][size_t(osc)];const auto& g=geometry[size_t(osc)];
    const bool first=!s.live||s.age!=age;
    if(!first&&(s.lastFrame+1!=frame||s.mode!=mode))fail("route gap or warp mode change");
    alignas(32) double steps[16];
    for(int i=0;i<16;i+=4){
        auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),
          _mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
        _mm256_store_pd(steps+i,step);
        if(_mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(step,_mm256_setzero_pd(),_CMP_GT_OQ),
          _mm256_cmp_pd(step,_mm256_set1_pd(.5),_CMP_LT_OQ)))!=15)fail("unsupported exact phase step");
    }
    if(first){
        if(count){++starts[size_t(osc)];if(s.live)++steals[size_t(osc)];}
        s=Slot{};s.live=true;s.age=age;s.mode=mode;s.previous=amount;
        for(int i=0;i<16;++i)if(!wrapValid(ph[i]))fail("phase outside [0,1)");
        if(candidate){
            // Establish pre-onset periodic correction history using the first
            // supplied rate and shape (not actual pre-note automation).
            // Anchor the first real phase exactly after the bounded backfill.
            constexpr int history=26;
            for(int i=0;i<16;++i){auto p=ph[i]-history*steps[i];s.stack.phase[i]=p-std::floor(p);}
            for(int64_t n=-history;n<0;++n)s.stack.tick<false>(eventTables(),n,steps,g.weight.data(),g.stereo.data(),mode,amount,amount);
        }
        std::copy_n(ph,16,s.stack.phase);
    }else if(count){
        if(std::memcmp(ph,s.stack.phase,sizeof s.stack.phase)!=0)fail("external phase changed");
        ++phaseChecks[size_t(osc)];
    }
    s.lastFrame=frame;const auto n=s.n++;
    const auto p=size_t(n)&(buffer-1),r=size_t(n-aggregate::delay)&(buffer-1);
    s.gain[p]=gain;s.width[p]=width;
    float a=0,b=0;
    if(candidate){
        const auto oldWrap=s.stack.wraps,oldSplit=s.stack.splits,oldBack=s.stack.backwards;
        const auto v=count?s.stack.tick<false,true>(eventTables(),n,steps,g.weight.data(),g.stereo.data(),mode,s.previous,amount):
            s.stack.tick<false,false>(eventTables(),n,steps,g.weight.data(),g.stereo.data(),mode,s.previous,amount);
        a=v[0];b=v[1];std::copy_n(s.stack.phase,16,ph);
        if(count){wraps[size_t(osc)]+=s.stack.wraps-oldWrap;splits[size_t(osc)]+=s.stack.splits-oldSplit;backwards[size_t(osc)]+=s.stack.backwards-oldBack;}
    }else{
        const auto shape=Shape::prepare(mode,amount);
        for(int i=0;i<16;i+=4){
            auto q=_mm256_add_pd(_mm256_loadu_pd(ph+i),_mm256_load_pd(steps+i));
            q=_mm256_sub_pd(q,_mm256_and_pd(_mm256_cmp_pd(q,_mm256_set1_pd(1.),_CMP_GE_OQ),_mm256_set1_pd(1.)));
            _mm256_storeu_pd(ph+i,q);alignas(16)float x[4];_mm_store_ps(x,warpopt::wave4(packedTable(),shape,q,_mm256_load_pd(steps+i)));
            for(int k=0;k<4;++k){const float y=x[k]*g.weight[size_t(i+k)];a+=y;b+=y*g.stereo[size_t(i+k)];}
        }
        if(count)std::copy_n(ph,16,s.stack.phase);
        s.mid[p]=a;s.side[p]=b;a=s.mid[r];b=s.side[r];
    }
    s.previous=amount;
    if(count)++calls[size_t(osc)];
    if(n<aggregate::delay){if(count)++startup[size_t(osc)];return;}
    mid+=a*s.gain[r];side+=b*s.gain[r]*s.width[r];
}
void AggregateBank::terminal(int slot,int osc,const double*ratios,const double*spreads,double rate,double detune,int mode,float amount,
    std::array<std::array<float,2>,aggregate::delay>& out) noexcept{
    auto& s=states[size_t(slot)][size_t(osc)];const auto& g=geometry[size_t(osc)];
    if(!candidate||count||!s.live||s.mode!=mode||s.previous!=amount)fail("terminal proof");
    alignas(32) double steps[16];
    for(int i=0;i<16;i+=4){
        auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),
          _mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
        _mm256_store_pd(steps+i,step);
        if(_mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(step,_mm256_setzero_pd(),_CMP_GT_OQ),
          _mm256_cmp_pd(step,_mm256_set1_pd(.5),_CMP_LT_OQ)))!=15)fail("terminal step");
    }
    // For last real n=L-1, earliest deposited index is n'-25.
    // Only future n'=L through L+24 can influence any real source
    // timestamp; later terminal samples cannot. All relevant indices in
    // this bounded interval are unique modulo the 128 sample ring.
    constexpr int support=1-aggregate::K;
    static_assert(support<=aggregate::delay&&aggregate::delay+support+aggregate::W<aggregate::N);
    const auto L=s.n;
    for(int i=0;i<support;++i)s.stack.terminalEventFrame(eventTables(),L+i,steps,g.weight.data(),g.stereo.data(),mode,amount);
    for(int i=0;i<aggregate::delay;++i){
        const auto r=L+i-aggregate::delay;
        if(r<0){out[i]={};continue;}
        const auto j=aggregate::Stack::wrap(r);const auto k=size_t(r)&(buffer-1);
        const float a=s.stack.raw[0][j]+s.stack.cor[0][j],b=s.stack.raw[1][j]+s.stack.cor[1][j];
        float mid=0,side=0;mid+=a*s.gain[k];side+=b*s.gain[k]*s.width[k];out[i]={mid,side};
    }
    s.live=false; // the caller transports all actual aged timestamps
}
void AggregateBank::report(int sc) const noexcept{
    if(!enabled)return;
    std::printf("QA_AGGREGATE_MODE,%d,%d,%d\n",sc,int(candidate),aggregate::delay);
    if(count)for(int o=0;o<2;++o){const auto i=size_t(o);std::printf("QA_AGGREGATE_COUNTS,%d,%d",sc,o);
        for(auto value:{calls[i],starts[i],steals[i],retirements[i],startup[i],phaseChecks[i],wraps[i],splits[i],backwards[i]})
            std::printf(",%llu",static_cast<unsigned long long>(value));
        std::printf("\n");
    }
}
}
