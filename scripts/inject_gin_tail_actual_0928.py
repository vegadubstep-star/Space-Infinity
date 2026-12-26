"""Extend the actual full-rate independent-note route through A/B melt and post filter."""
from pathlib import Path
root=Path("native-vst3")
def replace(s,a,b):
    assert s.count(a)==1,(a,s.count(a))
    return s.replace(a,b)
def patch(path,fn):
    p=root/path;p.write_text(fn(p.read_text()))
def header(s):
    s=replace(s,'#include "GinActualCohort0928.h"','#include "GinActualCohort0928.h"\n#include "GinActualTailCohort0928.h"')
    s=replace(s,'std::array<uint64_t,6> ginSourceCountsForTesting','std::array<uint64_t,8> ginSourceCountsForTesting')
    return replace(s,'std::array<uint64_t,6> diagnosticGinCounts','std::array<uint64_t,8> diagnosticGinCounts')
patch("Source/PluginProcessor.h",header)
def processor(s):
    s=replace(s,"    padframe0928::Bank padFrameBank;","    padframe0928::Bank padFrameBank;\n    infinity::gin0928::tail::Bank ginTailBank;")
    assert s.count("diagnosticGinSource==4")==3
    s=s.replace("diagnosticGinSource==4","(diagnosticGinSource==4||diagnosticGinSource==6)")
    s=replace(s,"const auto consumeGin=[&]","const auto prepareGinAB=[&]")
    # Separately compute the original A/B ordered mixer, then the original
    # sub/noise continuation. Only complete qualified cohorts lift melt.
    start=s.index("        const auto prepareGinAB=")
    end=s.index("        const auto consumePadPacket=",start)
    block=s[start:end]
    split="            if(v.source==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f)"
    block=replace(block,split,"""            packet.raw=raw;packet.rawSide=rawSide;packet.bypass=bypass;packet.bypassSide=bypassSide;
            framePackets[voiceSlot]=packet;
        };
        const auto consumeGinRest=[&](size_t voiceSlot,bool meltPrepared){
            const auto& q=ginDeferred[voiceSlot];auto& v=voices[voiceSlot];
            auto packet=framePackets[voiceSlot];
            float raw=packet.raw,rawSide=packet.rawSide,rawSub=packet.rawSub,bypass=packet.bypass,bypassSide=packet.bypassSide;
            const float voiceGain1=packet.voiceGain1,voiceGain2=packet.voiceGain2;
            if(!meltPrepared&&v.source==0&&melt>0&&voiceGain1>0.000001f&&voiceGain2>0.000001f)""")
    s=s[:start]+block+s[end:]
    # Canonical scalar fallback always owns restored downstream states.
    s=replace(s,"            const auto voiceSlot=packet.slot;auto& v=voices[voiceSlot];",
"""            const auto voiceSlot=packet.slot;auto& v=voices[voiceSlot];
#if defined(__x86_64__) || defined(_M_X64)
            ginTailBank.release(voiceSlot,v);
#endif""")
    s=replace(s,"            if(diagnosticPadFrameBank)padFrameBank.release(voiceSlot,v);",
"""            ginTailBank.release(voiceSlot,v);
            if(diagnosticPadFrameBank)padFrameBank.release(voiceSlot,v);""")
    s=replace(s,"                for(size_t n=0;n<8;++n)if(ginMask&(uint32_t(1)<<(base+n)))consumeGin(base+n,a[n],b[n],va,vb);",
"""                const bool liftMelt=diagnosticGinSource>=5&&full;
                if(liftMelt){
                    for(size_t n=0;n<8;++n)prepareGinAB(base+n,a[n],b[n],va,vb);
                    infinity::gin0928::tail::meltEight(framePackets.data(),base,melt,bounded?&diagnosticGinBank->tanhTable:nullptr);
                    // Positive active melt coverage, independent of source weight.
                    for(size_t n=0;n<8;++n){
                        const auto& packet=framePackets[base+n];
                        if(melt>0&&packet.voiceGain1>1.e-6f&&packet.voiceGain2>1.e-6f)++diagnosticGinCounts[6];
                        consumeGinRest(base+n,true);
                    }
                }else{
                    for(size_t n=0;n<8;++n)if(ginMask&(uint32_t(1)<<(base+n))){
                        prepareGinAB(base+n,a[n],b[n],va,vb);consumeGinRest(base+n,false);
                    }
                }""")
    # Only groups made entirely of Gin synth-source packets qualify. All
    # original partial and legacy routes keep the scalar continuation.
    s=replace(s,"                for(size_t k=base;k<base+8;++k)if(padFrameMask&(uint32_t(1)<<k))consumePadPacket(framePackets[k],full);",
"""                const bool liftTail=diagnosticGinSource>=5&&full&&(ginMask&mask)==mask;
                if(liftTail){
                    float level[8];infinity::SecondaryFilter* secondaryState[8];
                    for(size_t n=0;n<8;++n){
                        const auto k=base+n;auto& v=voices[k];
                        ginTailBank.acquire(k,v);
                        level[n]=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);
                        secondaryState[n]=&v.secondaryFilter;
                    }
                    const infinity::gin0928::tail::Controls controls{filterMode,character,dcCoefficient,drive,voltageBlend,matchFilter,signatureCoefficients,secondary,colour,voltageColour};
                    infinity::gin0928::tail::Result result;
                    infinity::gin0928::tail::runEight(ginTailBank,framePackets.data(),base,level,secondaryState,controls,
                        diagnosticGinSource==6?&diagnosticGinBank->tanhTable:nullptr,result);
                    ++diagnosticGinCounts[7];
                    for(size_t n=0;n<8;++n){
                        const size_t k=base+n;auto& v=voices[k];const auto& packet=framePackets[k];
                        if(matchFilter){filterInputPower+=result.inputPower[n];filterOutputPower+=result.outputPower[n];}
                        float voiceL=result.left[n],voiceR=result.right[n];
                        if(nativeCircuitOnset&&v.declickRemaining>0&&v.source==0)
                            infinity::VoiceOnsetFade::beforeCircuit(voiceL,voiceR,v.declickRemaining,v.declickLength,true);
                        float centreWeight=0.f;
                        if(voiced){centreWeight=1-std::max({packet.voiceGain1>1.e-8f?std::abs(pan[0]):0.f,packet.voiceGain2>1.e-8f?std::abs(pan[1]):0.f,packet.voiceSubLevel>1.e-8f?std::abs(pan[2]):0.f,packet.voiceNoise>1.e-8f?std::abs(pan[3]):0.f});}
                        postFrame.audio[2*k]=voiceL;postFrame.audio[2*k+1]=voiceR;postFrame.centreWeight[k]=centreWeight;
                        postFrame.mask|=uint32_t(1)<<k;
                    }
                }else for(size_t k=base;k<base+8;++k)if(padFrameMask&(uint32_t(1)<<k))consumePadPacket(framePackets[k],full);""")
    s=replace(s,"    for(size_t k=0;k<padframe0928::notes;++k)padFrameBank.release(k,voices[k]);",
"""    for(size_t k=0;k<padframe0928::notes;++k){ginTailBank.release(k,voices[k]);padFrameBank.release(k,voices[k]);}""")
    return s
patch("Source/PluginProcessor.cpp",processor)
def cmake(s):
    a="Source/GinActualCohort0928.cpp Source/PositiveSaw.cpp"
    assert s.count(a)==3
    s=s.replace(a,"Source/GinActualCohort0928.cpp Source/GinActualTailCohort0928.cpp Source/PositiveSaw.cpp")
    s+="""
add_executable(SpaceInfinityGinActualTail0928 Tests/GinActualTailTest0928.cpp Source/GinActualTailCohort0928.cpp)
set_property(TARGET SpaceInfinityGinActualTail0928 PROPERTY CXX_STANDARD 20)
if(MSVC)
  target_compile_options(SpaceInfinityGinActualTail0928 PRIVATE /fp:precise)
else()
  target_compile_options(SpaceInfinityGinActualTail0928 PRIVATE -ffp-contract=off -fno-fast-math)
endif()
"""
    return s
patch("CMakeLists.txt",cmake)
def test(s):
    s=replace(s,"mode!=23&&mode!=31&&mode!=39","mode!=31&&mode!=39&&mode!=47&&mode!=55")
    s=replace(s,"mode==23?2:mode==31?3:4","mode==31?3:mode==39?4:mode==47?5:6")
    s=replace(s,'        set("osc1Blend",.75f);set("osc2Blend",.75f);','        set("osc1Blend",.75f);set("osc2Blend",.75f);\n        // Two controlled dry/wet melt stress cases. Same literal setting\n        // and input SHA in all four arms; original factory files unchanged.\n        if(ci==3||ci==5)set("oscMelt",.35f);\n        std::cout<<"MELT TEST "<<ci<<" "<<get("oscMelt")<<std::endl;\n')
    s=replace(s,'        const auto inputHash=juce::SHA256(inputFile).toHexString();',"""        const auto inputHash=juce::SHA256(inputFile).toHexString();
        // Preserve both real byte streams for independent exact structural
        // comparison of complete state; never alter the loaded DSP input.
        if(!inputFile.copyFileTo(out.getChildFile(basename+"-factory-state.bin"))||
           !out.getChildFile(basename+"-loaded-state.bin").replaceWithData(state.getData(),state.getSize()))
            throw std::runtime_error("state identity evidence write failed");""")
    return replace(s,"gin_cohort_reject\\n","gin_cohort_reject,gin_melt_ages,gin_tail_groups\\n")
patch("Tests/PadStackQuick0928.h",test)
print("Applied full-rate independent-note Gin melt and post-filter cohort with canonical fallback")
