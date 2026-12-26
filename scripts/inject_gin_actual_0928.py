"""Scoped actual processor new-source path only. Apply after pad-stack/frame-bank injection.
No production source change in git, no installer, no legacy-state promotion."""
from pathlib import Path
root=Path("native-vst3")
def replace(p,a,b):
    p=root/p;s=p.read_text();assert s.count(a)==1,(str(p),a,s.count(a));p.write_text(s.replace(a,b))
replace("Source/PluginProcessor.h",'#include "OscillatorPhaseBank.h"','#include "OscillatorPhaseBank.h"\n#include "GinNativeSource0928.h"')
replace("Source/PluginProcessor.h","    bool diagnosticPadFrameBank=false;","""    bool diagnosticPadFrameBank=false;
    int diagnosticGinSource=0; // 0 legacy, 1 new scalar, 2 new AVX2
    std::unique_ptr<infinity::gin0928::Bank> diagnosticGinBank;
    std::array<std::array<int,2>,24> diagnosticGinHint{};
    std::array<uint64_t,4> diagnosticGinCounts{};
""")
replace("Source/PluginProcessor.h","    void usePadFrameBankForTesting(bool enabled) noexcept {","""    void useGinSourceForTesting(int mode) noexcept {diagnosticGinSource=mode;diagnosticGinCounts.fill(0);}
    std::array<uint64_t,4> ginSourceCountsForTesting() const noexcept {return diagnosticGinCounts;}
    void usePadFrameBankForTesting(bool enabled) noexcept {""")
replace("Source/PluginProcessor.cpp","    renderOversampling=diagnosticRenderRate;","""    renderOversampling=diagnosticRenderRate;
    diagnosticGinBank.reset();
    if(diagnosticGinSource!=0)diagnosticGinBank=std::make_unique<infinity::gin0928::Bank>(sampleRate*renderOversampling);
    diagnosticGinHint={};diagnosticGinCounts.fill(0);""")
replace("Source/PluginProcessor.cpp","    const auto prepareStack=[&](auto& rates,int count,float amount,int oscillator){","""    // New source mode is explicit and selected before prepareToPlay. This
    // narrow scoped test does not migrate/persist it or claim legacy sound.
    const bool ginBlock=diagnosticGinSource!=0&&diagnosticGinBank&&renderOversampling==4&&
        manualUnison&&param("cleanVCO")>.5f&&warp1==0&&warp2==0&&
        wave>=0&&wave<=1&&secondWave>=0&&secondWave<=1&&
        unison1>=1&&unison1<=8&&unison2>=1&&unison2<=8&&
        unisonSettings[0].groups()==1&&unisonSettings[1].groups()==1&&
        unisonSettings[0].mode==0&&unisonSettings[1].mode==0;
    const auto prepareStack=[&](auto& rates,int count,float amount,int oscillator){
        if(ginBlock){
            const auto& settings=unisonSettings[size_t(oscillator)];
            // Original UI range is +/- cents; Gin range is total semitones.
            const auto geometry=infinity::gin0928::Geometry::make(count,2.f*settings.amount*settings.range*.01f,0.f);
            for(int t=0;t<count;++t)rates[size_t(t)]=geometry.ratio[size_t(t)];
            return;
        }""")
replace("Source/PluginProcessor.cpp","                const auto oscIndex=size_t(oscillator);","""                const auto oscIndex=size_t(oscillator);
                if(diagnosticGinSource!=0){
                    // Fail coverage rather than pretending an unsupported
                    // scan/warp/stack was exercised by the new source. This
                    // limited test mode is not a shipping fallback policy.
                    const bool eligible=ginBlock&&v.source==0&&warp==0&&scan==0.f&&
                        wtSpread[oscIndex]==0.f&&count>=1&&count<=8&&
                        stackGeometry[oscIndex].total==count&&voiceSlot<diagnosticGinHint.size();
                    if(eligible){
                        infinity::gin0928::Input input;
                        input.baseRate=rate;input.localSpread=.5198603854*(voiceDetune-smoothedDetune)*detuneScale;
                        input.width=width;input.gain=gain;input.count=count;input.shape=shape;
                        const auto packet=infinity::gin0928::prepare(*diagnosticGinBank,rates.data(),input,diagnosticGinHint[voiceSlot][oscIndex]);
#if defined(__x86_64__) || defined(_M_X64)
                        if(diagnosticGinSource==2&&useAvx2Saw&&count==8){
                            infinity::gin0928::eight(packet,phaseBank.data(),raw,rawSide);
                            ++diagnosticGinCounts[2];
                        }else
#endif
                            infinity::gin0928::scalar(packet,phaseBank.data(),count,raw,rawSide);
                        ++diagnosticGinCounts[0];diagnosticGinCounts[1]+=uint64_t(count);
                        rememberWarp();return;
                    }
                    ++diagnosticGinCounts[3];
                }""")
# Existing native compiler architecture-guarded AVX2 file list, after frame bank injection.
p=root/"CMakeLists.txt";s=p.read_text();anchor="Source/PadFrameBank0928.cpp Source/PositiveSaw.cpp";assert s.count(anchor)==3
s=s.replace(anchor,"Source/PadFrameBank0928.cpp Source/GinNativeSource0928.cpp Source/PositiveSaw.cpp")
# Add baseline scalar TU only to main target (not AVX2 property lists).
anchor="Source/GateShapes.cpp Source/UnisonSawCpu.cpp";assert s.count(anchor)==1
s=s.replace(anchor,anchor+" Source/GinNativeSourceScalar0928.cpp")
s += """
add_executable(SpaceInfinityGinActualSource0928 Tests/GinActualSourceTest0928.cpp Source/GinNativeSourceScalar0928.cpp Source/GinNativeSource0928.cpp)
set_property(TARGET SpaceInfinityGinActualSource0928 PROPERTY CXX_STANDARD 20)
if(MSVC)
  target_compile_options(SpaceInfinityGinActualSource0928 PRIVATE /fp:precise)
else()
  target_compile_options(SpaceInfinityGinActualSource0928 PRIVATE -ffp-contract=off -fno-fast-math)
endif()
"""
p.write_text(s)
replace("Tests/PadStackQuick0928.h",'    if(mode<0||mode>7)throw std::runtime_error("pad mode");','    if(mode!=7&&mode!=15&&mode!=23)throw std::runtime_error("Gin actual mode");')
replace("Tests/PadStackQuick0928.h",'set("osc1Unison",16);set("osc2Unison",16);set("osc1Stack",0);set("osc2Stack",0);','''set("osc1Unison",8);set("osc2Unison",8);set("osc1Stack",0);set("osc2Stack",0);
        // Explicit new-source revoicing of representative real loaded pads.
        // Do not edit the original factory state. Same overrides in every arm.
        // Preserve all ENV/filter/melt/sub/noise/pitch/FX and original MIDI.
        for(auto id:{"osc1UnisonMode","osc2UnisonMode","osc1Warp","osc2Warp","wavetableScan","osc2WTPos","osc1WTSpread","osc2WTSpread"})set(id,0);
        set("wave",0);set("osc2Wave",2);set("cleanVCO",1);
        set("osc1Blend",.75f);set("osc2Blend",.75f);''')
replace("Tests/PadStackQuick0928.h",'        p->usePadFrameBankForTesting((mode&4)!=0);','''        p->usePadFrameBankForTesting((mode&4)!=0);
        p->useGinSourceForTesting(mode==15?1:mode==23?2:0);''')
replace("Tests/PadStackQuick0928.h",'if(geometry!=std::array<int,4>{16,16,16,16})throw std::runtime_error("actual geometry not full positive 16x2");','if(geometry!=std::array<int,4>{8,8,8,8})throw std::runtime_error("actual geometry not full positive 8x2");')
replace("Tests/PadStackQuick0928.h",'frame_groups\\n','frame_groups,gin_calls,gin_tap_samples,gin_simd,gin_fallback\\n')
replace("Tests/PadStackQuick0928.h",'        for(auto x:routes)sum<<\',\'<<x;sum<<\',\'<<p->padFrameGroupsForTesting()<<\'\\n\';sum.flush();','''        const auto gin=p->ginSourceCountsForTesting();
        for(auto x:routes)sum<<','<<x;sum<<','<<p->padFrameGroupsForTesting();
        for(auto x:gin)sum<<','<<x;sum<<'\\n';sum.flush();''')
replace("Tests/PadStackQuick0928.h",'        writer.reset();','''        writer.reset();
        {std::ofstream raw(out.getChildFile(basename+"-host.f32").getFullPathName().toStdString(),std::ios::binary);
        raw.write(reinterpret_cast<const char*>(hostPCM.data()),std::streamsize(hostPCM.size()*sizeof(float)));
        if(!raw)throw std::runtime_error("raw host write");}''')
print("Applied actual Gin source 8x2 test route with original processor filter/melt/FX")
