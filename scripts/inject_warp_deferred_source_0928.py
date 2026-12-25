"""CI-only defer exact direct, non-FOH source writes to independent frame stage."""
from pathlib import Path
root=Path("native-vst3/Source")
def edit(name,old,new):
 p=root/name;s=p.read_text();assert s.count(old)==1,(name,old,s.count(old));p.write_text(s.replace(old,new))
edit("AggregateStorage.h","bool Direct=false> std::array","bool Direct=false,bool WriteOnly=false> std::array")
edit("Aggregate.h","bool Count,bool Direct> inline std::array","bool Count,bool Direct,bool WriteOnly> inline std::array")
edit("Aggregate.h","  std::array<float,2> out{};\n  for(int c=0;c<2;++c){","""  std::array<float,2> out{};
  static_assert(!WriteOnly || (Direct && !FOH));
  if constexpr(!WriteOnly) for(int c=0;c<2;++c){""")
edit("AggregateBank.h",'#include "AggregateStorage.h"','#include "AggregateStorage.h"\n#include <cstdlib>')
edit("AggregateBank.h","    void advance() noexcept { ++frame; }","""    // One fixed-size packet per current note and oscillator. No worker or
    // callback allocation. The current sample's output depends only on
    // events through n-7; current write reaches at earliest n-25.
    struct alignas(32) Deferred {
        double steps[16]{};
        double* phase=nullptr;
        int64_t n=0;
        int slot=0,osc=0,mode=0;
        float prev=0,amount=0;
    };
    std::array<Deferred,slots*2> queue{};
    size_t queued=0;
    bool deferred=false;
    uint64_t submitted=0,flushed=0,peakQueue=0;
    void flushDeferred() noexcept;
    void advance() noexcept { if(queued)std::abort(); ++frame; }""")
edit("AggregateBank.cpp","    enabled=active;candidate=useCandidate;count=countRoutes;frame=0;","""    enabled=active;candidate=useCandidate;count=countRoutes;frame=0;
    queued=0;submitted=flushed=peakQueue=0;
    deferred=std::getenv("INFINITY_QA_DEFERRED_SOURCE")!=nullptr;
    if(deferred&&!(active&&useCandidate))fail("deferred source requires direct candidate");""")
edit("AggregateBank.cpp","    if(!enabled)return;\n    for(int o=0;o<2;++o){auto& s=states","""    if(!enabled)return;
    if(deferred)for(size_t i=0;i<queued;++i)if(queue[i].slot==slot)fail("retire with uncommitted source");
    for(int o=0;o<2;++o){auto& s=states""")
edit("AggregateBank.cpp","    if(candidate){\n        const auto oldWrap","""    if(deferred){
        static_assert(aggregate::delay>1-aggregate::K);
        static_assert(aggregate::N>aggregate::delay+aggregate::K+aggregate::W-2);
        if(!candidate||!direct||queued>=queue.size())fail("unsupported deferred route or queue full");
        auto& q=queue[queued++];q.phase=ph;q.n=n;q.slot=slot;q.osc=osc;q.mode=mode;q.prev=s.previous;q.amount=amount;
        std::copy_n(steps,16,q.steps);
        const int rr=aggregate::Stack::wrap(n-aggregate::delay);
        a=s.stack.raw[0][rr]+s.stack.cor[0][rr];
        b=s.stack.raw[1][rr]+s.stack.cor[1][rr];
        s.stack.cor[0][rr]=s.stack.cor[1][rr]=0;
        if(count){++submitted;peakQueue=(std::max)(peakQueue,uint64_t(queued));}
    }else if(candidate){
        const auto oldWrap""")
edit("AggregateBank.cpp","void AggregateBank::report(int sc) const noexcept{","""void AggregateBank::flushDeferred() noexcept{
    if(!deferred)return;
    for(size_t i=0;i<queued;++i){
        const auto& q=queue[i];auto& s=states[size_t(q.slot)][size_t(q.osc)];const auto& g=geometry[size_t(q.osc)];
        if(!s.live||s.n!=q.n+1||s.lastFrame!=frame)fail("deferred state changed before flush");
        const auto oldWrap=s.stack.wraps,oldSplit=s.stack.splits,oldBack=s.stack.backwards;
        if(count){
            s.stack.tick<false,true,true,true>(eventTables(),q.n,q.steps,g.weight.data(),g.stereo.data(),q.mode,q.prev,q.amount,q.phase);
            std::copy_n(q.phase,16,s.stack.phase);
            wraps[size_t(q.osc)]+=s.stack.wraps-oldWrap;splits[size_t(q.osc)]+=s.stack.splits-oldSplit;backwards[size_t(q.osc)]+=s.stack.backwards-oldBack;
            ++flushed;
        }else s.stack.tick<false,false,true,true>(eventTables(),q.n,q.steps,g.weight.data(),g.stereo.data(),q.mode,q.prev,q.amount,q.phase);
    }
    queued=0;
}
void AggregateBank::report(int sc) const noexcept{
    if(queued)fail("report with uncommitted source");
    if(deferred&&count&&submitted!=flushed)fail("source packet count mismatch");
    std::printf("QA_DEFERRED_SOURCE,%d,%d,%llu,%llu,%llu\\n",sc,int(deferred),
      static_cast<unsigned long long>(submitted),static_cast<unsigned long long>(flushed),static_cast<unsigned long long>(peakQueue));""")
# Exact prior X direct source dependency check after prepare. Do not allow
# deferred scheduling on FM, other modes or dry reference routes.
edit("PluginProcessor.cpp",'    qaAggregate.direct=std::getenv("INFINITY_QA_AGGREGATE_DIRECT")!=nullptr;',
'''    qaAggregate.direct=std::getenv("INFINITY_QA_AGGREGATE_DIRECT")!=nullptr;
    if(qaAggregate.deferred&&!qaAggregate.direct)std::abort();''')
edit("PluginProcessor.cpp","        if(qaTailAge.enabled){\n            // Detached ring survives slot reset/retire.","""        if(qaAggregate.deferred)qaAggregate.flushDeferred();
        if(qaTailAge.enabled){
            // Detached ring survives slot reset/retire.""")
print("Injected exact direct source read-before-write, bounded frame-local queue; no new latency.")
