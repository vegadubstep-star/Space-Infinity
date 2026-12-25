import pathlib
root=pathlib.Path("native-vst3/Source")
def edit(f, pairs):
 p=root/f;s=p.read_text()
 for a,b in pairs:
  assert s.count(a)==1,(f,a,s.count(a))
  s=s.replace(a,b)
 p.write_text(s)
p=root/'Aggregate.h';s=p.read_text();start=s.index(' template<bool FOH,bool Count,bool Direct,bool WriteOnly> inline std::array<float,2> Stack::tick');end=s.index('\n }',start)+len('\n }')
fn=s[start:end]
assert 'return out;' in fn
fn=fn.replace('template<bool FOH,bool Count,bool Direct,bool WriteOnly> inline std::array<float,2> Stack::tick(const Tables&t,int64_t n,const double*steps,const float*w,const float*st,int mode,float prev,float amount,double* external)', 'template<bool Count,bool Cohort> inline std::array<float,2> Stack::tickFused(const Tables&t,int64_t n,const double* ratios,const double* spreads,double rate,double detune,const float*w,const float*st,int mode,float prev,float amount,double* external,const warpstudy::Shape& prepared,const warpstudy::Shape& before,const double* factors)')
fn=fn.replace('  const auto shape=warpstudy::Shape::prepare(mode,amount),last=warpstudy::Shape::prepare(mode,prev);','  constexpr bool FOH=false, Direct=true, WriteOnly=false;\n  const auto shape=Cohort?prepared:warpstudy::Shape::prepare(mode,amount),last=Cohort?before:warpstudy::Shape::prepare(mode,prev);')
old='   const auto a=Direct?_mm256_loadu_pd(external+i):_mm256_load_pd(phase+i),step=_mm256_loadu_pd(steps+i),end=_mm256_add_pd(a,step),one=_mm256_set1_pd(1.);'
new='''   const auto one=_mm256_set1_pd(1.),a=_mm256_loadu_pd(external+i);
   const auto factor=Cohort?_mm256_load_pd(factors+i):_mm256_add_pd(one,_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i)));
   const auto step=_mm256_mul_pd(_mm256_mul_pd(_mm256_set1_pd(rate),_mm256_loadu_pd(ratios+i)),factor);
   if(_mm256_movemask_pd(_mm256_and_pd(_mm256_cmp_pd(step,_mm256_setzero_pd(),_CMP_GT_OQ),_mm256_cmp_pd(step,_mm256_set1_pd(.5),_CMP_LT_OQ)))!=15)std::abort();
   const auto end=_mm256_add_pd(a,step);'''
assert old in fn;fn=fn.replace(old,new)
fn=fn.replace('   _mm256_store_pd(old,a);','   alignas(32) double steps[4];_mm256_store_pd(steps,step);\n   _mm256_store_pd(old,a);').replace('const double stepv=steps[v]','const double stepv=steps[k]')
p.write_text(s[:end]+'\n'+fn+s[end:])
edit('AggregateStorage.h', [(' static double rawSample',' template<bool Count,bool Cohort> std::array<float,2> tickFused(const Tables&,int64_t,const double*,const double*,double,double,const float*,const float*,int,float,float,double*,const warpstudy::Shape&,const warpstudy::Shape&,const double*);\n static double rawSample')])
edit('AggregateBank.h', [('#include "AggregateStorage.h"','#include "AggregateStorage.h"\n#include "CleanWarpSaw.h"'),('    bool deferred=false;', '''    struct alignas(32) Cohort {
        double factors[16]{};
        const double* spreads=nullptr;
        double detune=0;
        float amount=0,prev=0;
        int mode=0;
        uint64_t frame=~uint64_t(0);
        Shape shape{},before{};
    };
    std::array<Cohort,2> sourceCohort{};
    int fusedMode=0;
    uint64_t cohortHits=0,cohortMisses=0;
    bool deferred=false;''')])
edit('AggregateBank.cpp',[
 ('    queued=0;submitted=flushed=peakQueue=0;', '''    queued=0;submitted=flushed=peakQueue=0;
    fusedMode=std::getenv("INFINITY_QA_FUSED_SOURCE")?std::atoi(std::getenv("INFINITY_QA_FUSED_SOURCE")):0;
    if(fusedMode<0||fusedMode>2)fail("bad fused source mode");
    sourceCohort={};cohortHits=cohortMisses=0;'''),
 ('    alignas(32) double steps[16];\n    for(int i=0;i<16;i+=4){', '''    const bool fused=fusedMode&&candidate&&direct&&!deferred;
    alignas(32) double steps[16];
    if(!fused||first)for(int i=0;i<16;i+=4){'''),
 ('        if(direct){\n            v=count?', '''        if(fused){
            auto& c=sourceCohort[size_t(osc)];
            if(fusedMode==2){
                if(c.frame!=frame||c.spreads!=spreads||c.detune!=detune||c.mode!=mode||c.prev!=s.previous||c.amount!=amount){
                    if(count)++cohortMisses;
                    c.frame=frame;c.spreads=spreads;c.detune=detune;c.mode=mode;c.prev=s.previous;c.amount=amount;
                    c.shape=Shape::prepare(mode,amount);c.before=Shape::prepare(mode,s.previous);
                    for(int i=0;i<16;i+=4)_mm256_store_pd(c.factors+i,_mm256_add_pd(_mm256_set1_pd(1.),_mm256_mul_pd(_mm256_set1_pd(detune),_mm256_loadu_pd(spreads+i))));
                }else if(count)++cohortHits;
                v=count?s.stack.tickFused<true,true>(eventTables(),n,ratios,spreads,rate,detune,g.weight.data(),g.stereo.data(),mode,s.previous,amount,ph,c.shape,c.before,c.factors):
                        s.stack.tickFused<false,true>(eventTables(),n,ratios,spreads,rate,detune,g.weight.data(),g.stereo.data(),mode,s.previous,amount,ph,c.shape,c.before,c.factors);
            }else{
                v=count?s.stack.tickFused<true,false>(eventTables(),n,ratios,spreads,rate,detune,g.weight.data(),g.stereo.data(),mode,s.previous,amount,ph,c.shape,c.before,c.factors):
                        s.stack.tickFused<false,false>(eventTables(),n,ratios,spreads,rate,detune,g.weight.data(),g.stereo.data(),mode,s.previous,amount,ph,c.shape,c.before,c.factors);
            }
            if(count)std::copy_n(ph,16,s.stack.phase);
        }else if(direct){
            v=count?''')
])
