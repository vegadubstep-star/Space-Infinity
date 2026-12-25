"""CI-only chronological 7-frame source tile; exact delayed output, no worker."""
from pathlib import Path
root=Path("native-vst3/Source")
def edit(name,old,new):
 p=root/name;s=p.read_text();assert s.count(old)==1,(name,old,s.count(old));p.write_text(s.replace(old,new))
edit("AggregateStorage.h","constexpr int N=128,R=24,Q=256,W=56,K=-24,FIR=56,FK=-25,delay=32;","constexpr int N=128,R=24,Q=256,W=56,K=-24,FIR=56,FK=-25,delay=32;\nconstexpr int tileLength=delay+K-1;\nstatic_assert(tileLength==7);")
edit("AggregateStorage.h"," static int wrap(int64_t x)"," template<bool Count,typename Packet> void tickTile(const Tables&,const Packet*,int,const float*,const float*);\n static int wrap(int64_t x)")
# Fused across a tap quad over time. Raw sums retain each frame's original
# four vector accumulations; corrections replay in exact frame/quad/lane order.
edit("Aggregate.h"," inline double Stack::rawSample",''' template<bool Count,typename Packet> inline void Stack::tickTile(const Tables&t,const Packet* q,int len,const float*w,const float*st){
  assert(len>0&&len<=tileLength);
  struct Cross {alignas(32) double old[4];unsigned masks;};
  Cross ev[tileLength][4];
  warpstudy::Shape shape[tileLength+1];
  shape[0]=warpstudy::Shape::prepare(q[0].mode,q[0].prev);
  for(int j=0;j<len;++j){
   assert(q[j].mode==q[0].mode&&q[j].phase==q[0].phase&&q[j].n==q[0].n+j);
   if(j)assert(q[j].prev==q[j-1].amount);
   shape[j+1]=warpstudy::Shape::prepare(q[j].mode,q[j].amount);
  }
  __m128 mid[tileLength],side[tileLength];
  for(int j=0;j<len;++j)mid[j]=side[j]=_mm_setzero_ps();
  const auto one=_mm256_set1_pd(1.),zero=_mm256_setzero_pd();
  auto* ph=q[0].phase;
  for(int i=0;i<16;i+=4){
   auto a=_mm256_loadu_pd(ph+i);
   const auto weight=_mm_loadu_ps(w+i),stereo=_mm_loadu_ps(st+i);
   for(int j=0;j<len;++j){
    const auto step=_mm256_load_pd(q[j].steps+i),end=_mm256_add_pd(a,step);
    const auto crossed=_mm256_cmp_pd(end,one,_CMP_GE_OQ);
    const auto p=_mm256_sub_pd(end,_mm256_and_pd(crossed,one));
    const auto off=_mm256_sub_pd(p,_mm256_set1_pd(shape[j+1].split));
    const auto& sh=shape[j+1];
    const auto rawv=_mm256_blendv_pd(_mm256_sub_pd(_mm256_add_pd(_mm256_set1_pd(sh.A*sh.split),_mm256_mul_pd(_mm256_set1_pd(sh.B),off)),one),_mm256_sub_pd(_mm256_mul_pd(_mm256_set1_pd(sh.A),p),one),_mm256_cmp_pd(off,zero,_CMP_LT_OQ));
    const auto x=_mm_mul_ps(_mm256_cvtpd_ps(rawv),weight);
    mid[j]=_mm_add_ps(mid[j],x);side[j]=_mm_add_ps(side[j],_mm_mul_ps(x,stereo));
    const auto d0=_mm256_sub_pd(a,_mm256_set1_pd(shape[j].split)),d1=_mm256_sub_pd(end,_mm256_set1_pd(sh.split));
    auto up=[&](auto b){return _mm256_and_pd(_mm256_cmp_pd(d0,b,_CMP_LT_OQ),_mm256_cmp_pd(d1,b,_CMP_GE_OQ));};
    auto down=[&](auto b){return _mm256_and_pd(_mm256_cmp_pd(d0,b,_CMP_GT_OQ),_mm256_cmp_pd(d1,b,_CMP_LE_OQ));};
    const unsigned wm=_mm256_movemask_pd(crossed),u0=_mm256_movemask_pd(up(zero)),dn0=_mm256_movemask_pd(down(zero)),u1=wm?_mm256_movemask_pd(up(one)):0;
    auto& evt=ev[j][i/4];evt.masks=wm|(u0<<4)|(dn0<<8)|(u1<<12);
    if(evt.masks)_mm256_store_pd(evt.old,a);
    a=p;
   }
   _mm256_storeu_pd(ph+i,a);
  }
  for(int j=0;j<len;++j){
   const auto n=q[j].n;const double ds=shape[j+1].split-shape[j].split;
   const float prev=q[j].prev,amount=q[j].amount;const int mode=q[j].mode;
   for(int i=0;i<16;i+=4){
    const auto& evt=ev[j][i/4];const unsigned m=evt.masks;
    if(!m)continue;
    for(int k=0;k<4;++k){
     const unsigned bit=1u<<k;const int v=i+k;
     if(!(m&(bit|(bit<<4)|(bit<<8)|(bit<<12))))continue;
     const float weight=w[v],sd=weight*st[v];const double step=q[j].steps[v];const double old=evt.old[k];
     if(m&bit){
      const double f=(1-old)/step,fc=(std::min)(1.,f);
      const auto at=warpstudy::Shape::prepare(mode,double(prev)+(double(amount)-prev)*fc);
      event<false,Count,true>(t,n,fc,-2.f,float((at.A-at.B)*step),weight,sd);if constexpr(Count)++wraps;
     }
     auto splitEvent=[&](int target,int direction){
      const double f=(target-(old-shape[j].split))/(step-ds),fc=(std::min)(1.,f);
      const auto at=warpstudy::Shape::prepare(mode,double(prev)+(double(amount)-prev)*fc);
      event<false,Count,false>(t,n,fc,0.f,float(direction*(at.B-at.A)*(step-ds)),weight,sd);
      if constexpr(Count){++splits;if(direction<0)++backwards;}
     };
     if(m&(bit<<4))splitEvent(0,1);if(m&(bit<<8))splitEvent(0,-1);if(m&(bit<<12))splitEvent(1,1);
    }
   }
   const auto a=_mm_hadd_ps(mid[j],mid[j]),b=_mm_hadd_ps(side[j],side[j]);const int p=wrap(n);
   raw[0][p]=_mm_cvtss_f32(_mm_hadd_ps(a,a));raw[1][p]=_mm_cvtss_f32(_mm_hadd_ps(b,b));
  }
 }
 inline double Stack::rawSample''')
edit("AggregateBank.h","    std::array<Deferred,slots*2> queue{};","""    std::array<Deferred,slots*2> queue{};
    struct Tile {std::array<Deferred,aggregate::tileLength> packet{};int records=0;};
    std::array<Tile,slots*2> tiles{};
    int tileMode=0;
    uint64_t tileFirst=0,tileCalls=0,tilePackets=0,tileFull=0,tilePeak=0;
    void finishFrame() noexcept;""")
edit("AggregateBank.h","    void advance() noexcept { if(queued)std::abort(); ++frame; }","    void advance() noexcept { if(queued&&!tileMode)std::abort(); ++frame; }")
edit("AggregateBank.cpp","    deferred=std::getenv(\"INFINITY_QA_DEFERRED_SOURCE\")!=nullptr;","""    deferred=std::getenv("INFINITY_QA_DEFERRED_SOURCE")!=nullptr;
    tileMode=std::getenv("INFINITY_QA_SOURCE_TILE")?std::atoi(std::getenv("INFINITY_QA_SOURCE_TILE")):0;
    if(tileMode<0||tileMode>2||(tileMode&&!deferred))fail("invalid source tile mode");
    for(auto& t:tiles)t.records=0;
    tileFirst=tileCalls=tilePackets=tileFull=tilePeak=0;""")
edit("AggregateBank.cpp","    if(deferred)for(size_t i=0;i<queued;++i)if(queue[i].slot==slot)fail(\"retire with uncommitted source\");","""    if(tileMode&&queued)flushDeferred();
    if(deferred)for(size_t i=0;i<queued;++i)if(queue[i].slot==slot)fail("retire with uncommitted source");""")
edit("AggregateBank.cpp","    if(first){\n        if(count)","    if(first){\n        if(tileMode&&tiles[size_t(2*slot+osc)].records)fail(\"new generation with pending tile\");\n        if(count)")
edit("AggregateBank.cpp","        if(!candidate||!direct||queued>=queue.size())fail(\"unsupported deferred route or queue full\");\n        auto& q=queue[queued++];","""        if(!candidate||!direct)fail("unsupported deferred route");
        Deferred* dest=nullptr;
        if(tileMode){
            auto& t=tiles[size_t(2*slot+osc)];
            if(t.records>=aggregate::tileLength||queued>=slots*2*aggregate::tileLength)fail("tile overflow");
            if(!queued)tileFirst=frame;
            if(frame-tileFirst>=aggregate::tileLength)fail("tile read would overlap pending write");
            if(t.records&&(t.packet[size_t(t.records-1)].n+1!=n||t.packet[0].phase!=ph))fail("noncontiguous tile");
            dest=&t.packet[size_t(t.records++)];++queued;
        }else{
            if(queued>=queue.size())fail("deferred overflow");
            dest=&queue[queued++];
        }
        auto& q=*dest;""")
edit("AggregateBank.cpp","void AggregateBank::flushDeferred() noexcept{\n    if(!deferred)return;","""void AggregateBank::finishFrame() noexcept{
    if(!deferred)return;
    if(!tileMode||(queued&&frame-tileFirst+1>=aggregate::tileLength))flushDeferred();
}
void AggregateBank::flushDeferred() noexcept{
    if(!deferred||!queued)return;
    if(tileMode){
        for(int slot=0;slot<slots;++slot)for(int osc=0;osc<2;++osc){
            auto& t=tiles[size_t(2*slot+osc)];if(!t.records)continue;
            auto& s=states[size_t(slot)][size_t(osc)];const auto& g=geometry[size_t(osc)];
            const auto* q=t.packet.data();int len=t.records;
            if(!s.live||s.n!=q[len-1].n+1||s.lastFrame>frame||frame-s.lastFrame>aggregate::tileLength)fail("tile state changed");
            const auto oldWrap=s.stack.wraps,oldSplit=s.stack.splits,oldBack=s.stack.backwards;
            if(tileMode==2){
                if(count)s.stack.tickTile<true>(eventTables(),q,len,g.weight.data(),g.stereo.data());
                else s.stack.tickTile<false>(eventTables(),q,len,g.weight.data(),g.stereo.data());
            }else for(int j=0;j<len;++j){
                if(count)s.stack.tick<false,true,true,true>(eventTables(),q[j].n,q[j].steps,g.weight.data(),g.stereo.data(),q[j].mode,q[j].prev,q[j].amount,q[j].phase);
                else s.stack.tick<false,false,true,true>(eventTables(),q[j].n,q[j].steps,g.weight.data(),g.stereo.data(),q[j].mode,q[j].prev,q[j].amount,q[j].phase);
            }
            if(count){
                std::copy_n(q[0].phase,16,s.stack.phase);
                wraps[size_t(osc)]+=s.stack.wraps-oldWrap;splits[size_t(osc)]+=s.stack.splits-oldSplit;backwards[size_t(osc)]+=s.stack.backwards-oldBack;
                flushed+=len;++tileCalls;tilePackets+=len;if(len==aggregate::tileLength)++tileFull;tilePeak=(std::max)(tilePeak,uint64_t(len));
            }
            queued-=len;t.records=0;
        }
        if(queued)fail("unflushed packets");
        return;
    }""")
edit("AggregateBank.cpp","    if(queued)fail(\"report with uncommitted source\");","""    if(queued)fail("report with uncommitted source");
    std::printf("QA_SOURCE_TILE,%d,%d,%llu,%llu,%llu,%llu\\n",sc,tileMode,
      static_cast<unsigned long long>(tileCalls),static_cast<unsigned long long>(tilePackets),static_cast<unsigned long long>(tileFull),static_cast<unsigned long long>(tilePeak));""")
# Commit before any MIDI/phase read or generation change. End block always.
edit("PluginProcessor.cpp","        if(midiDue){flushSparse(true);if(upgraded)flushIdlePhases(s);}","        if(midiDue){if(qaAggregate.tileMode)qaAggregate.flushDeferred();flushSparse(true);if(upgraded)flushIdlePhases(s);}")
edit("PluginProcessor.cpp","        if(qaAggregate.deferred)qaAggregate.flushDeferred();","        if(qaAggregate.deferred)qaAggregate.finishFrame();")
edit("PluginProcessor.cpp","    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase","    if(qaAggregate.tileMode)qaAggregate.flushDeferred();\n    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase")
print("Injected exact seven-frame source production tile with chronological correction replay.")
