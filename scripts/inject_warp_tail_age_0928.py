"""CI-only old processed contribution retiming / pending source loss audit."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/"native-vst3"
def patch(file,pairs):
 p=root/file;s=p.read_text()
 for a,b in pairs:
  assert s.count(a)==1,(file,a,s.count(a));s=s.replace(a,b,1)
 p.write_text(s)
(root/"Source/TailAgeProbe.h").write_text(r'''#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
namespace warpstudy {
struct TailAgeProbe {
    static constexpr unsigned delay=32,slots=24;
    struct Pair {float l=0,r=0;};
    std::array<std::array<Pair,slots>,delay> ring{};
    std::array<Pair,slots> due{};
    std::array<uint64_t,4> counts{}; // nonzero old fade packets, retirement packets, emitted, stranded-at-slot
    bool enabled=false,count=false;
    unsigned pos=0;
    void prepare(bool e,bool c) noexcept {ring={};due={};pos=0;counts={};enabled=e;count=c;}
    void advance() noexcept {due=ring[pos];ring[pos]={};}
    void send(unsigned slot,float l,float r,bool retire) noexcept {
        if(slot>=slots)std::abort();
        auto& p=ring[pos][slot];p.l+=l;p.r+=r;
        if(count&&(l!=0||r!=0))++counts[retire?1:0];
    }
    Pair take(unsigned slot,bool stranded=false) noexcept {
        auto p=due[slot];due[slot]={};
        if(count&&(p.l!=0||p.r!=0)){++counts[2];if(stranded)++counts[3];}
        return p;
    }
    void finish() noexcept {pos=(pos+1)&(delay-1);}
};
}
''')
patch("Source/PluginProcessor.h",[
 ('#include "AgeOnsetFilterProbe.h"','#include "AgeOnsetFilterProbe.h"\n#include "TailAgeProbe.h"'),
 ('    warpstudy::AgeOnsetFilterProbe qaAgeOnsetFilter;','    warpstudy::AgeOnsetFilterProbe qaAgeOnsetFilter;\n    warpstudy::TailAgeProbe qaTailAge;'),
 ('    auto qaAgeOnsetFilterCountsForTesting() const noexcept {return qaAgeOnsetFilter.counts;}','''    auto qaAgeOnsetFilterCountsForTesting() const noexcept {return qaAgeOnsetFilter.counts;}
    auto qaTailAgeCountsForTesting() const noexcept {return qaTailAge.counts;}
    bool qaTailAgeForTesting() const noexcept {return qaTailAge.enabled;}
    auto qaPendingSourceCountsForTesting() const noexcept {return qaAggregate.pendingLoss;}
    auto qaPendingSourceEnergyForTesting() const noexcept {return qaAggregate.pendingEnergy;}''')])
patch("Source/PluginProcessor.cpp",[
 ('    qaAgeOnsetFilter.prepare(ageOnsetFilterMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);','''    qaAgeOnsetFilter.prepare(ageOnsetFilterMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);
    const bool tailAge=std::getenv("INFINITY_QA_TAIL_AGE")!=nullptr;
    if(tailAge&&ageOnsetFilterMode!=2)std::abort();
    qaTailAge.prepare(tailAge,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);'''),
 ('        if(qaAggregate.enabled)qaAggregate.advance();','''        if(qaAggregate.enabled)qaAggregate.advance();
        if(qaTailAge.enabled)qaTailAge.advance();'''),
 ('            if(v.declickRemaining>0){\n                if(nativeCircuitOnset&&v.source==0)','''            if(qaTailAge.enabled){
                if(!nativeCircuitOnset||v.source!=0||v.pressureFade>0)std::abort();
                const unsigned slot=unsigned(&v-voices.data());
                if(v.declickRemaining>0){
                    const float t=infinity::VoiceOnsetFade::gain(v.declickRemaining,v.declickLength);
                    qaTailAge.send(slot,v.tailL*(1-t),v.tailR*(1-t),false);
                    --v.declickRemaining;
                }
                const auto q=qaTailAge.take(slot);voiceL+=q.l;voiceR+=q.r;
            }else if(v.declickRemaining>0){
                if(nativeCircuitOnset&&v.source==0)'''),
 ('v.lastL=v.tailL*fade;v.lastR=v.tailR*fade;sumVoice(voiceSlot,v.lastL,v.lastR);--v.retireRemaining;continue;', '''v.lastL=v.tailL*fade;v.lastR=v.tailR*fade;
                if(qaTailAge.enabled){qaTailAge.send(unsigned(voiceSlot),v.lastL,v.lastR,true);
                    const auto q=qaTailAge.take(unsigned(voiceSlot));v.lastL=q.l;v.lastR=q.r;}
                sumVoice(voiceSlot,v.lastL,v.lastR);--v.retireRemaining;continue;'''),
 ('        const float matched=studioFlow?filterLevelMatch.process(matchFilter,filterInputPower,filterOutputPower):1;','''        if(qaTailAge.enabled){
            // Detached ring survives slot reset/retire. No contribution is
            // suppressed merely because the original generation no longer exists.
            for(unsigned slot=0;slot<24;++slot){
                const auto q=qaTailAge.take(slot,true);
                out+=(q.l+q.r)*.5f;side+=(q.l-q.r)*.5f;
            }
            qaTailAge.finish();
        }
        const float matched=studioFlow?filterLevelMatch.process(matchFilter,filterInputPower,filterOutputPower):1;''')])
patch("Source/AggregateBank.h",[
 ('    void retire(int slot) noexcept;','''    std::array<uint64_t,4> pendingLoss{}; // steals/retirements × oscillator, valid known-source frames
    std::array<double,4> pendingEnergy{};
    void auditPending(const Slot&,int osc,bool retired) noexcept;
    void retire(int slot) noexcept;''')])
patch("Source/AggregateBank.cpp",[
 ('retirements={};\n    if(enabled)', 'retirements={};pendingLoss={};pendingEnergy={};\n    if(enabled)'),
 ('void AggregateBank::retire(int slot) noexcept{','''void AggregateBank::auditPending(const Slot& s,int osc,bool retired) noexcept{
    if(!count||!candidate||!direct||!s.live)return;
    const auto idx=size_t(osc+2*int(retired));
    // These contributions have already been generated. Later symmetric
    // event corrections may still change them; not a complete drain or oracle.
    for(int64_t n=(std::max)(int64_t(0),s.n-aggregate::delay);n<s.n;++n){
        const auto r=aggregate::Stack::wrap(n);const auto p=size_t(n)&(buffer-1);
        const float m=(s.stack.raw[0][r]+s.stack.cor[0][r])*s.gain[p];
        const float sd=(s.stack.raw[1][r]+s.stack.cor[1][r])*s.gain[p]*s.width[p];
        ++pendingLoss[idx];pendingEnergy[idx]+=double(m)*m+double(sd)*sd;
    }
}
void AggregateBank::retire(int slot) noexcept{'''),
 ('if(count)++retirements[size_t(o)];s.live=false;','if(count)++retirements[size_t(o)];auditPending(s,o,true);s.live=false;'),
 ('        s=Slot{};s.live=true;s.age=age;', '        auditPending(s,osc,false);s=Slot{};s.live=true;s.age=age;')])
patch("Tests/RealtimeStress0928.h",[
 ('        std::printf("QA_AGE_ONSET_FILTER_MODE,%d,%u\\n",scenario,p->qaAgeOnsetFilterModeForTesting());','''        std::printf("QA_AGE_ONSET_FILTER_MODE,%d,%u\\n",scenario,p->qaAgeOnsetFilterModeForTesting());
        std::printf("QA_TAIL_AGE,%d,%d\\n",scenario,int(p->qaTailAgeForTesting()));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_TAIL_COUNTS,%d",scenario);
            for(auto v:p->qaTailAgeCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(v));
            std::printf("\\nQA_PENDING_SOURCE,%d",scenario);
            for(auto v:p->qaPendingSourceCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(v));
            for(auto v:p->qaPendingSourceEnergyForTesting())std::printf(",%.17g",v);
            std::printf("\\n");
        }''')])
print("Tail-age retiming and count-only pending source loss anchors verified.")
