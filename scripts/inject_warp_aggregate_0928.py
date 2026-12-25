"""CI-only explicit delayed-source architecture probe, applied after F's proof."""
import shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/'native-vst3/Source';test=root/'native-vst3/Tests/RealtimeStress0928.h'
cmake=root/'native-vst3/CMakeLists.txt'
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
for name in ('Aggregate.h','AggregateStorage.h','AggregateBank.h','AggregateBank.cpp'):
    dst=src/name;assert not dst.exists(),dst
    shutil.copyfile(root/'scripts/research-aggregate-warp-0928'/name,dst)
# Restrict the AVX2 implementation to the exact existing isolated compiler TU list.
s=cmake.read_text()
a='Source/WarpProbe.cpp Source/UnisonSineContiguous.cpp'
assert s.count(a)==3
cmake.write_text(s.replace(a,'Source/WarpProbe.cpp Source/AggregateBank.cpp Source/UnisonSineContiguous.cpp'))
h=src/'PluginProcessor.h';s=h.read_text()
s=once(s,'#include "WarpControlSlew.h"','#include "WarpControlSlew.h"\n#include "AggregateBank.h"')
s=once(s,'    bool qaWarpControlEnabled=false,qaFineDependencies=false;', '''    bool qaWarpControlEnabled=false,qaFineDependencies=false;
    warpstudy::AggregateBank qaAggregate;''')
s=once(s,'    std::array<uint64_t,5> qaFineLocalCountsForTesting() const noexcept {return qaFineLocalCounts;}',
'''    std::array<uint64_t,5> qaFineLocalCountsForTesting() const noexcept {return qaFineLocalCounts;}
    void qaAggregateReportForTesting(int scenario) const noexcept {qaAggregate.report(scenario);}''')
h.write_text(s)
p=src/'PluginProcessor.cpp';s=p.read_text()
s=once(s,'    if(renderOversampling==1&&useAvx2Saw)warpprobe::prepare(true);','''    if(renderOversampling==1&&useAvx2Saw)warpprobe::prepare(true);
    const bool aggregateRequested=std::getenv("INFINITY_QA_WARP_AGGREGATE")!=nullptr;
    if(aggregateRequested&&!(renderOversampling==1&&useAvx2Saw&&warpprobe::enabled()))
        std::abort(); // explicit diagnostic must never silently substitute a different path
    qaAggregate.prepare(aggregateRequested,std::getenv("INFINITY_QA_WARP_AGGREGATE_CANDIDATE")!=nullptr,
        std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);''')
s=once(s,'void SpaceInfinityProcessor::retireVoice(Voice& v){v.active=false;',
'''void SpaceInfinityProcessor::retireVoice(Voice& v){if(qaAggregate.enabled)qaAggregate.retire(int(&v-voices.data()));v.active=false;''')
s=once(s,'        unisonTopology[size_t(oscillator)]=pitchTopology+(softUnison?512:0)+(ensembleUnison?1024:0)+(warmthProbe*4096);',
'''        unisonTopology[size_t(oscillator)]=pitchTopology+(softUnison?512:0)+(ensembleUnison?1024:0)+(warmthProbe*4096);
        if(qaAggregate.enabled)qaAggregate.configureGeometry(oscillator,geometry.total,geometry.weights.data(),geometry.stereoSpread.data());''')
s=once(s,'    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);',
'''    for(int s=0;s<b.getNumSamples();++s){
        if(qaAggregate.enabled)qaAggregate.advance();
        const auto& scalar=scalarFrame.next(readScalarFrame);''')
s=once(s,'''                    warpprobe::render(phaseBank.data(),rates.data(),geometry.spread.data(),geometry.weights.data(),geometry.stereoSpread.data(),
                        rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);''','''                    if(qaAggregate.enabled)
                        qaAggregate.render(int(voiceSlot),oscillator,uint64_t(v.age),phaseBank.data(),rates.data(),geometry.spread.data(),
                            rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);
                    else
                        warpprobe::render(phaseBank.data(),rates.data(),geometry.spread.data(),geometry.weights.data(),geometry.stereoSpread.data(),
                            rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);''')
# The experiment is scoped to the prior proven uniform full16 routes. Abort
# before a generic route can return an undelayed source in either arm.
s=once(s,'''                if(gain==0.0f){
                    rememberWarp();phase+=rate*rates[0];''','''                if(gain==0.0f){
                    if(qaAggregate.enabled)std::abort();
                    rememberWarp();phase+=rate*rates[0];''')
s=once(s,'''                if(sparseEligible&&stackLevel*stackMinWeight[oscIndex]>0.f){
                    sparseOscWork.render''','''                if(sparseEligible&&stackLevel*stackMinWeight[oscIndex]>0.f){
                    if(qaAggregate.enabled)std::abort();
                    sparseOscWork.render''')
s=once(s,'''                if(compactFrame&&sharedUnison&&count>1){
#if defined(__x86_64__) || defined(_M_X64)''','''                if(compactFrame&&sharedUnison&&count>1){
                    if(qaAggregate.enabled)std::abort();
#if defined(__x86_64__) || defined(_M_X64)''')
s=once(s,'''                // Full native edge mix: plain poly-unison doesn't need generic''','''                if(qaAggregate.enabled)std::abort();
                // Full native edge mix: plain poly-unison doesn't need generic''')
p.write_text(s)
s=test.read_text()
s=once(s,'        warpprobe::reportCounts(scenario);','''        warpprobe::reportCounts(scenario);
        p->qaAggregateReportForTesting(scenario);''')
test.write_text(s)
print("Verified precise F source anchors, injected source-delay research only.")
