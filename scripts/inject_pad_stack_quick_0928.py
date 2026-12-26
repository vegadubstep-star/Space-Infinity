"""CI-only exact 4x table stack candidate. No production source is edited in git."""
from pathlib import Path
root=Path("native-vst3")
def replace(p,a,b):
    path=root/p
    s=path.read_text()
    assert s.count(a)==1,(p,a,s.count(a))
    path.write_text(s.replace(a,b))
replace("Source/PhysicalWaveBank.h",
    "    float sample(double phase,int wave,float scan,double increment,float lodHint=-1) const noexcept {",
    """    // Caller has established the authored physical waveform family.
    CustomTableQuality::FrameRead frameRead(int wave,float scan) const noexcept {
        return quality[size_t(wave-first)]->frameRead(scan);
    }
    float sample(double phase,int wave,float scan,double increment,float lodHint=-1) const noexcept {""")
replace("Source/PluginProcessor.cpp",
    "float SpaceInfinityProcessor::oscillatorFrameSample(double phase,int wave,float position,double phaseIncrement,bool bandlimited,bool forceTable,float lodHint){",
    """namespace {
const infinity::PhysicalWaveBank& physicalWaveBankForPadProbe() {
    static const auto physical=infinity::PhysicalWaveBank::build();
    return *physical;
}
}
float SpaceInfinityProcessor::oscillatorFrameSample(double phase,int wave,float position,double phaseIncrement,bool bandlimited,bool forceTable,float lodHint){""")
replace("Source/PluginProcessor.cpp",
    "if(bandlimited&&wave>=4&&wave<=9){static const auto physical=infinity::PhysicalWaveBank::build();return physical->sample(phase,wave,position,phaseIncrement,lodHint);}",
    "if(bandlimited&&wave>=4&&wave<=9)return physicalWaveBankForPadProbe().sample(phase,wave,position,phaseIncrement,lodHint);")
replace("Source/PluginProcessor.h","    bool diagnosticGuardedLegacyLod=false;",
    """    bool diagnosticPadTables=false,diagnosticCountPadTables=false;
    std::array<uint64_t,6> diagnosticPadTableCounts{};
    bool diagnosticGuardedLegacyLod=false;""")
replace("Source/PluginProcessor.h","    void useGuardedLegacyLodForTesting(bool enabled) noexcept {diagnosticGuardedLegacyLod=enabled;}",
    """    void usePadTablesForTesting(bool enabled,bool count=false) noexcept {
        diagnosticPadTables=enabled; diagnosticCountPadTables=count;
        diagnosticPadTableCounts.fill(0);
    }
    std::array<uint64_t,6> padTableCountsForTesting() const noexcept {return diagnosticPadTableCounts;}
    std::array<int,4> padGeometryForTesting() const noexcept {
        std::array<int,4> result{};
        for(size_t o=0;o<2;++o){
            const auto& g=unisonGeometry[o];result[o]=g.total;
            for(int i=0;i<g.total;++i)if(g.weights[size_t(i)]>0.f)++result[2+o];
        }
        return result;
    }
    void useGuardedLegacyLodForTesting(bool enabled) noexcept {diagnosticGuardedLegacyLod=enabled;}""")
replace("Source/PluginProcessor.cpp",
    """                // A clean, unwarped custom stack shares its two frame pointers""",
    """#if defined(__x86_64__) || defined(_M_X64)
                // Same immutable table/mipmap bank and exact existing LOD
                // interpolation for clean physical/custom stacks. The usual
                // raw, heterogeneous, zero weight and out-of-bound routes are
                // retained. No rate, phase, envelope, FX, or tail change.
                if(diagnosticPadTables&&renderOversampling==4&&sharedUnison&&cleanVco&&count>1&&
                   (shape==30||(shape>=4&&shape<=9))&&warp>=0&&warp<=4&&
                   (!manualUnison||(wtSpread[oscIndex]==0.f&&(warp==0||warpSpread[oscIndex]==0.f)))&&
                   (warp==0||v.priorWarpSpread[oscIndex]==0.f)&&std::isfinite(rate)&&std::isfinite(scan)&&
                   std::isfinite(amount)&&std::isfinite(modulator)&&
                   (warp==0||(std::isfinite(v.priorWarpAmount[oscIndex])&&std::isfinite(v.priorWarpMod[oscIndex])))&&
                   canVectorWarp16()){
                    // The eager constructor read above still initializes the
                    // singleton, and the retained media snapshot owns custom.
                    const auto f=shape==30?renderTable.quality->frameRead(scan):physicalWaveBankForPadProbe().frameRead(shape,scan);
                    const infinity::BuiltinFrameRead band{f.first,f.second,f.blend};
                    const auto index=shape==30?3u:0u;
                    if(reuseLod){
                        infinity::renderAdjacentTable16(phaseBank.data(),rates.data(),unisonRateRamps[oscIndex].logarithms.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,baseLod,allTopMip,
                            band,stackLevel,width,raw,rawSide);
                        if(diagnosticCountPadTables)++diagnosticPadTableCounts[index];
                    }else{
                        // The custom/physical mip-zero is the original raw
                        // frame, including the exactly-zero PM derivative.
                        const infinity::WarpedFrameRead read{band,f.first,f.second};
                        infinity::renderVectorWarp16(phaseBank.data(),rates.data(),geometry.spread.data(),
                            geometry.weights.data(),geometry.stereoSpread.data(),rate,detuneOffset,
                            warp,juce::jlimit(0.f,1.f,amount),modulator,v.priorWarpMode[oscIndex]==warp,
                            juce::jlimit(0.f,1.f,v.priorWarpAmount[oscIndex]),v.priorWarpMod[oscIndex],
                            read,stackLevel,width,raw,rawSide);
                        if(diagnosticCountPadTables)++diagnosticPadTableCounts[index+(warp==0?1u:2u)];
                    }
                    rememberWarp();return;
                }
#endif
                // A clean, unwarped custom stack shares its two frame pointers""")
replace("Tests/Smoke.cpp",'#include "RealtimeStress0928.h"','#include "RealtimeStress0928.h"\n#include "PadStackQuick0928.h"')
replace("Tests/Smoke.cpp",'    if(argc>3&&juce::String(argv[1])=="--rate-architecture-0928"){',
    '''    if(argc>3&&juce::String(argv[1])=="--pad-stack-quick-0928")
        return padstackquick0928::run(juce::File(argv[2]),juce::String(argv[3]).getIntValue(),argc>4);
    if(argc>3&&juce::String(argv[1])=="--rate-architecture-0928"){''')
from pad_legacy_table_vector_0928 import patch_vector,patch_processor
patch_vector(root)
patch_processor(root)
print("Injected isolated same-binary 4x clean and raw pad stack candidate")
