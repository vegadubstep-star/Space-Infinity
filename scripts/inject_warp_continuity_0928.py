"""Apply only after the verified clean warp CI patch. No production integration."""
from pathlib import Path
import shutil
root=Path(__file__).resolve().parents[1]
src=root/"native-vst3/Source/PluginProcessor.cpp"
hdr=root/"native-vst3/Source/PluginProcessor.h"
test=root/"native-vst3/Tests/RealtimeStress0928.h"
dest=root/"native-vst3/Source/WarpControlSlew.h"
assert not dest.exists()
shutil.copyfile(root/"scripts/research-warp-continuity-0928/WarpControlSlew.h",dest)
def once(s,a,b):
 assert s.count(a)==1,(s.count(a),a)
 return s.replace(a,b,1)
s=hdr.read_text(encoding="utf-8")
s='#include "WarpControlSlew.h"\n'+s
s=once(s,'    std::array<juce::SmoothedValue<float>,2> tableScanSmoothing;bool tableScanPrimed=false;',
'''    std::array<warpstudy::ControlSlew,2> qaWarpControlSlew{};
    bool qaWarpControlEnabled=false;
    std::array<juce::SmoothedValue<float>,2> tableScanSmoothing;bool tableScanPrimed=false;''')
s=once(s,'    void resetLegacyDependenciesCountsForTesting() noexcept {diagnosticLegacyDependenciesCalls.fill(0);}',
'''    void resetLegacyDependenciesCountsForTesting() noexcept {diagnosticLegacyDependenciesCalls.fill(0);}
    std::array<uint64_t,6> qaWarpSlewCountsForTesting() const noexcept {
        return {qaWarpControlSlew[0].starts,qaWarpControlSlew[0].advances,qaWarpControlSlew[0].completed,
                qaWarpControlSlew[1].starts,qaWarpControlSlew[1].advances,qaWarpControlSlew[1].completed};
    }''')
hdr.write_text(s,encoding="utf-8")
s=src.read_text(encoding="utf-8")
s=once(s,'#include "WarpProbe.h"','#include "WarpProbe.h"\n#include <cstdlib>')
s=once(s,'    if(renderOversampling==1&&useAvx2Saw)warpprobe::prepare(true);',
'''    if(renderOversampling==1&&useAvx2Saw)warpprobe::prepare(true);
    qaWarpControlEnabled=std::getenv("INFINITY_QA_WARP_CONTROL_SLEW")!=nullptr;
    const bool countWarpControl=std::getenv("INFINITY_QA_COUNT_WARP_CONTROL")!=nullptr;
    for(auto& slew:qaWarpControlSlew)slew.prepare(sampleRate*renderOversampling,countWarpControl);''')
s=once(s,'    const double tune1=std::exp2(param("osc1Octave")',
'''    if(qaWarpControlEnabled){
        const bool cleanWarpControl=param("cleanVCO")>.5f;
        qaWarpControlSlew[0].set(cleanWarpControl?warp1:0,warpAmount1);
        qaWarpControlSlew[1].set(cleanWarpControl?warp2:0,warpAmount2);
    }
    const double tune1=std::exp2(param("osc1Octave")''')
s=once(s,'        const auto& scalar=scalarFrame.next(readScalarFrame);',
'''        const auto& scalar=scalarFrame.next(readScalarFrame);
        const float baseWarp1=qaWarpControlEnabled?qaWarpControlSlew[0].next():warpAmount1;
        const float baseWarp2=qaWarpControlEnabled?qaWarpControlSlew[1].next():warpAmount2;''')
s=once(s,'warpAmount1+.5f*movingModulation[26]','baseWarp1+.5f*movingModulation[26]')
s=once(s,'warpAmount2+.5f*movingModulation[27]','baseWarp2+.5f*movingModulation[27]')
# D tests only: extend the previously verified full 4x proof independently
# of the S global slew test. Unknown local routes still reject it.
s=once(s,'const bool legacyDependencies=renderOversampling==4&&diagnosticLegacyDependencies;',
'''const bool legacyDependencies=(renderOversampling==4||(nativeEdgeQuality&&researchWarp))&&diagnosticLegacyDependencies;''')
# For the separate count pass only, count original full-rate vector warps too.
s=once(s,'if(diagnosticCountLegacyLod&&diagnosticGuardedLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[size_t(warp)];',
'if(diagnosticCountLegacyLod&&renderOversampling==4)++diagnosticLegacyLodCalls[size_t(warp)];')
src.write_text(s,encoding="utf-8")
s=test.read_text(encoding="utf-8")
s=once(s,'#include "../Source/WarpProbe.h"','#include "../Source/WarpProbe.h"\n#include <cstdio>')
s=once(s,'    p->useLegacyDependenciesForTesting(rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_LEGACY_DEPENDENCIES")!=nullptr);\n    const bool countLegacyDependencies=rateArchitecture&&rateMultiplier==4&&std::getenv("INFINITY_COUNT_LEGACY_DEPENDENCIES")!=nullptr;',
'''    const bool qaDependencyRate=rateMultiplier==4||(rateMultiplier==1&&std::getenv("INFINITY_QA_WARP_CONTINUITY_SUITE")!=nullptr);
    p->useLegacyDependenciesForTesting(rateArchitecture&&qaDependencyRate&&std::getenv("INFINITY_LEGACY_DEPENDENCIES")!=nullptr);
    const bool countLegacyDependencies=rateArchitecture&&qaDependencyRate&&std::getenv("INFINITY_COUNT_LEGACY_DEPENDENCIES")!=nullptr;''')
# Explicit third, native-only moving test with separate local mix route
# (unsupported for the partial shared-control proof).
s=once(s,'||scenario==45||scenario==46;','||scenario==45||scenario==46||scenario==47;')
s=once(s,'if(scenario==44||scenario==45||scenario==46){','if(scenario==44||scenario==45||scenario==46||scenario==47){')
s=once(s,'if((scenario==44||scenario==46)&&std::getenv("INFINITY_CLEAN_WARP_SUITE"))','if((scenario==44||scenario==46||scenario==47)&&std::getenv("INFINITY_CLEAN_WARP_SUITE"))')
s=once(s,'                if(scenario==46){','''                if(scenario==47){
                    set(SpaceInfinityProcessor::lfoParameterId(1,"Enabled"),1);
                    set(SpaceInfinityProcessor::lfoParameterId(1,"Mode"),1);
                    set(SpaceInfinityProcessor::lfoParameterId(1,"Mono"),0);
                    set(SpaceInfinityProcessor::lfoParameterId(1,"Sync"),0);
                    set(SpaceInfinityProcessor::lfoParameterId(1,"Speed"),.49f);
                    set("modRoute5_0",8);set("modDepth5_0",.14f);
                }
                if(scenario==46){''')
s=once(s,'if((scenario==44||scenario==45)&&i%4==0){','if((scenario==44||scenario==45||scenario==47)&&i%4==0){')
s=once(s,'||scenario==45||scenario==46)&&(peakActive','||scenario==45||scenario==46||scenario==47)&&(peakActive')
s=once(s,'        p->prepareToPlay(rate,block);','''        p->prepareToPlay(rate,block);
        if(std::getenv("INFINITY_QA_WARP_CONTINUITY_SUITE"))
            std::printf("QA_WARP_LATENCY,%d,%d,%d\\n",scenario,rate,p->getLatencySamples());''')
s=once(s,'        warpprobe::reportCounts(scenario);','''        warpprobe::reportCounts(scenario);
        if(std::getenv("INFINITY_QA_COUNT_WARP_CONTROL")){
            std::printf("QA_WARP_CONTROL_COUNTS,%d",scenario);
            for(auto value:p->qaWarpSlewCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\n");
        }''')
s=once(s,'        measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,44,0,.75f,true);',
'''        measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,44,0,.75f,true);
        if(rateMultiplier==1&&std::getenv("INFINITY_QA_WARP_CONTINUITY_SUITE"))
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,47,0,.75f,true);''')
test.write_text(s,encoding="utf-8")
print("Warp continuity and independent note dependency exact injection anchors verified.")
