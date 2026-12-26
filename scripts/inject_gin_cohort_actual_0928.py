"""Actual independent-note source SIMD, after Gin scalar/per-note injection."""
from pathlib import Path
root=Path("native-vst3")
def replace(s,a,b):
    assert s.count(a)==1,(a,s.count(a))
    return s.replace(a,b)
def patch(path,fn):
    p=root/path;p.write_text(fn(p.read_text()))
def header(s):
    s=replace(s,'#include "GinNativeSource0928.h"','#include "GinNativeSource0928.h"\n#include "GinActualCohort0928.h"')
    s=s.replace('std::array<uint64_t,4> ginSourceCountsForTesting','std::array<uint64_t,6> ginSourceCountsForTesting')
    s=s.replace('std::array<uint64_t,4> diagnosticGinCounts','std::array<uint64_t,6> diagnosticGinCounts')
    return s
patch("Source/PluginProcessor.h",header)
def processor(s):
    s=replace(s,"diagnosticGinSource==2&&useAvx2Saw&&count==8","diagnosticGinSource>=2&&useAvx2Saw&&count==8")
    s=replace(s,"    padframe0928::Bank padFrameBank;","""    padframe0928::Bank padFrameBank;
    struct GinDeferred {
        padframe0928::Packet downstream;
        infinity::gin0928::Input a,b;
        double freq;
    };
    std::array<GinDeferred,padframe0928::notes> ginDeferred;""")
    # Keep the literal original downstream continuation. We substitute ONLY
    # the two source calls, and the already-evaluated per-note controls.
    start=s.index("            const float beforeA=raw,beforeSideA=rawSide;",s.index("const float sourceB=warp1"))
    end=s.index("#if defined(__x86_64__) || defined(_M_X64)\n            if(diagnosticPadFrameBank&&batchPost",start)
    tail=s[start:end]
    a=tail.index("            stack(v.phaseA,")
    b=tail.index("\n",a)
    tail=tail[:a]+"""            if(vectorA){raw+=a.mid;rawSide+=a.side;}
            else {const auto p=infinity::gin0928::prepare(*diagnosticGinBank,unisonRates1.data(),q.a,*a.hint);
                  infinity::gin0928::eight(p,a.phase,raw,rawSide);}"""+tail[b:]
    a=tail.index("            stack(v.phaseB,")
    b=tail.index("\n            {float mid=",a)
    tail=tail[:a]+"""            if(vectorB){raw+=b.mid;rawSide+=b.side;}
            else {const auto p=infinity::gin0928::prepare(*diagnosticGinBank,unisonRates2.data(),q.b,*b.hint);
                  infinity::gin0928::eight(p,b.phase,raw,rawSide);}"""+tail[b:]
    tail=replace(tail,"            }\n            if(v.source==0&&melt","            if(v.source==0&&melt")
    tail=replace(tail,"const float voiceNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);","const float voiceNoise=q.downstream.voiceNoise;")
    anchor="        const auto consumePadPacket=[&](padframe0928::Packet& packet,bool prepared){"
    s=replace(s,anchor,"""#if defined(__x86_64__) || defined(_M_X64)
        uint32_t ginMask=0;
        // The existing frame-bank condition guarantees that no original
        // downstream per-note state or mixer result was consumed before this
        // frame boundary. No future MIDI or note state enters this packet.
        const auto consumeGin=[&](size_t voiceSlot,const infinity::gin0928::CohortLane& a,
                                  const infinity::gin0928::CohortLane& b,bool vectorA,bool vectorB){
            const auto& q=ginDeferred[voiceSlot];auto& v=voices[voiceSlot];
            auto packet=q.downstream;
            float raw=packet.raw,rawSide=packet.rawSide,rawSub=packet.rawSub,bypass=packet.bypass,bypassSide=packet.bypassSide;
            const float voiceSignature=packet.voiceSignature,voiceGain1=packet.voiceGain1,voiceGain2=packet.voiceGain2;
            const float voiceWidth1=q.a.width,voiceWidth2=q.b.width;
            const double freq=q.freq;
"""+tail+"""            packet.raw=raw;packet.rawSide=rawSide;packet.rawSub=rawSub;packet.bypass=bypass;packet.bypassSide=bypassSide;
            if(filterMode>0){
                v.svf.prepare(packet.voiceG,1.4142f-packet.voiceRes*1.34f);if(filterMode==4)v.svfCascade.prepare(packet.voiceG,1.4142f);
                packet.filterG=v.svf.g;packet.inv=v.svf.reciprocal;packet.inv2=v.svfCascade.reciprocal;packet.damping=v.svf.damping;
            }
            framePackets[voiceSlot]=packet;padFrameMask|=uint32_t(1)<<voiceSlot;
            diagnosticGinCounts[0]+=2;diagnosticGinCounts[1]+=16;diagnosticGinCounts[2]+=2;
        };
#endif
"""+anchor)
    anchor="            const auto stack=[&](infinity::OscillatorPhaseBank& phaseBank,double rate,const auto& rates,"
    s=replace(s,anchor,"""#if defined(__x86_64__) || defined(_M_X64)
            if(diagnosticGinSource>=3&&ginBlock&&useAvx2Saw&&v.source==0&&unison1==8&&unison2==8&&
               scanA==0.f&&scanB==0.f&&wtSpread[0]==0.f&&wtSpread[1]==0.f&&
               stackGeometry[0].total==8&&stackGeometry[1].total==8&&voiceSlot<ginDeferred.size()&&
               diagnosticPadFrameBank&&batchPost&&voiceSignature>0.f&&stereoFilters&&refined&&filterMode>=0&&filterMode<=4){
                auto& q=ginDeferred[voiceSlot];
                const float voiceNoise=sharedNoise?commonNoise:juce::jlimit(0.0f,1.0f,levelForVoice(0,live[3])+.5f*movingModulation[11]);
                q.downstream={voiceSlot,raw,rawSide,rawSub,bypass,bypassSide,foundation,
                    voiceSignature,voiceFc,voiceOnePole,voiceRes,voiceG,
                    movingModulation[5],movingModulation[10],voiceGain1,voiceGain2,voiceSubLevel,voiceNoise};
                q.freq=freq;
                q.a.baseRate=freq*tune1*driftA/sr;q.a.localSpread=.5198603854*(voiceDetune-smoothedDetune)*spreadA;
                q.a.width=voiceWidth1;q.a.gain=voiceGain1;q.a.count=8;q.a.shape=wave;
                q.b.baseRate=freq*tune2*driftB*(1.0+(manualUnison?0:voiceDetune)+0.003*lfo*lfoDepth)/sr;
                q.b.localSpread=.5198603854*(voiceDetune-smoothedDetune)*spreadB;
                q.b.width=voiceWidth2;q.b.gain=voiceGain2;q.b.count=8;q.b.shape=secondWave;
                v.priorWarpMod[0]=sourceB;v.priorWarpMod[1]=sourceA;
                v.priorWarpAmount[0]=juce::jlimit(0.0f,1.0f,warpAmount1+.5f*movingModulation[26])*infinity::warpEnvelopeScale(warpEnvelope1,v.env,filterEnv,layerGainA,warpEnvDepthA);
                v.priorWarpAmount[1]=juce::jlimit(0.0f,1.0f,warpAmount2+.5f*movingModulation[27])*infinity::warpEnvelopeScale(warpEnvelope2,v.env,filterEnv,layerGainB,warpEnvDepthB);
                v.priorWarpSpread[0]=manualUnison?warpSpread[0]:0;v.priorWarpSpread[1]=manualUnison?warpSpread[1]:0;
                v.priorWarpMode[0]=warp1;v.priorWarpMode[1]=warp2;
                ginMask|=uint32_t(1)<<voiceSlot;continue;
            }
#endif
"""+anchor)
    anchor="#if defined(__x86_64__) || defined(_M_X64)\n        if(padFrameMask){"
    s=replace(s,anchor,"""#if defined(__x86_64__) || defined(_M_X64)
        if(ginMask){
            for(size_t base=0;base<padframe0928::notes;base+=8){
                const auto mask=uint32_t(255)<<base;
                if(!(ginMask&mask))continue;
                infinity::gin0928::CohortLane a[8],b[8];
                for(size_t n=0;n<8;++n){
                    const size_t k=base+n;
                    if(!(ginMask&(uint32_t(1)<<k)))continue;
                    auto& v=voices[k];auto& q=ginDeferred[k];
                    a[n]={q.a,v.phaseA.data(),&diagnosticGinHint[k][0]};
                    b[n]={q.b,v.phaseB.data(),&diagnosticGinHint[k][1]};
                }
                const bool full=(ginMask&mask)==mask;
                const bool bounded=diagnosticGinSource==4;
                const bool va=full&&infinity::gin0928::eightNotes(*diagnosticGinBank,unisonRates1.data(),a,bounded);
                const bool vb=full&&infinity::gin0928::eightNotes(*diagnosticGinBank,unisonRates2.data(),b,bounded);
                diagnosticGinCounts[4]+=uint64_t(va)+uint64_t(vb);
                diagnosticGinCounts[5]+=uint64_t(!va)+uint64_t(!vb);
                // A and B must be committed in original order. The B
                // addition uses the actual post-A incoming accumulator;
                // never pre-subtract an isolated B contribution.
                for(size_t n=0;n<8;++n)if(ginMask&(uint32_t(1)<<(base+n)))consumeGin(base+n,a[n],b[n],va,vb);
            }
        }
        if(padFrameMask){""")
    # Bounded arithmetic only in the new mode-39 synth path.
    # Original phase/pitch laws and every state age remain intact.
    anchor="            const bool calculateAttack=!shareNoteControls||localAttackNeeded;"
    s=replace(s,anchor,"""            const bool boundedGinMath=diagnosticGinSource==4&&ginBlock&&v.source==0;
            const auto ginExp2=[&](float exponent){return boundedGinMath?infinity::gin0928::math::exp2(exponent):std::exp2(exponent);};
"""+anchor)
    for expr in ("movingModulation[4]*3","movingModulation[9]*2","movingModulation[15]*2","timingExponent"):
        begin=s.index("            const bool boundedGinMath=")
        end=s.index("            const auto& kinetics=preparedNoteKinetics[voiceSlot];",begin)
        block=s[begin:end]
        block=replace(block,"std::exp2("+expr+")","ginExp2("+expr+")")
        s=s[:begin]+block+s[end:]
    s=replace(s,"std::sin(v.lifePhase+v.calibration.cutoff*3)","(boundedGinMath?infinity::gin0928::math::sine(v.lifePhase+v.calibration.cutoff*3):std::sin(v.lifePhase+v.calibration.cutoff*3))")
    s=replace(s,"{character,warmthDrive,warmthBias,warmthCentre,warmthScale},preFilterDrive>0);","{character,warmthDrive,warmthBias,warmthCentre,warmthScale},preFilterDrive>0,diagnosticGinSource==4&&ginBlock?&diagnosticGinBank->tanhTable:nullptr);")
    return s
patch("Source/PluginProcessor.cpp",processor)
def frame_header(s):
    s=replace(s,'#include "AnalogueResponse.h"','#include "AnalogueResponse.h"\n#include "GinActualMath0928.h"')
    return replace(s,"const Warmth&,bool) noexcept;","const Warmth&,bool,const infinity::gin0928::math::TanhTable* =nullptr) noexcept;")
patch("Source/PadFrameBank0928.h",frame_header)
def frame_body(s):
    s=replace(s,'#include "FloatTanh.h"','#include "FloatTanh.h"\n#include "GinActualMathAvx20928.h"')
    s=replace(s,"PFI M drive(M x,const infinity::MusicalDrive& q){","""PFI M drive(M x,const infinity::MusicalDrive& q,const infinity::gin0928::math::TanhTable* table) {
    if(table&&q.amount){auto y=infinity::gin0928::math::tanh8(m(x,s(q.gain)),*table);return a(x,m(s(q.wet),d(m(y,s(q.normalisation)),x)));}
""")
    s=replace(s,"const Warmth& warmth,bool doDrive) noexcept","const Warmth& warmth,bool doDrive,const infinity::gin0928::math::TanhTable* table) noexcept")
    s=replace(s,"l=drive(a(mm,ss),driveControl);r=drive(d(mm,ss),driveControl);","l=drive(a(mm,ss),driveControl,table);r=drive(d(mm,ss),driveControl,table);")
    return s
patch("Source/PadFrameBank0928.cpp",frame_body)
def cmake(s):
    a="Source/GinNativeSource0928.cpp Source/PositiveSaw.cpp"
    assert s.count(a)==3
    s=s.replace(a,"Source/GinNativeSource0928.cpp Source/GinActualCohort0928.cpp Source/PositiveSaw.cpp")
    s+="""
add_executable(SpaceInfinityGinActualCohort0928 Tests/GinActualCohortTest0928.cpp Source/GinNativeSourceScalar0928.cpp Source/GinNativeSource0928.cpp Source/GinActualCohort0928.cpp)
set_property(TARGET SpaceInfinityGinActualCohort0928 PROPERTY CXX_STANDARD 20)
if(MSVC)
  target_compile_options(SpaceInfinityGinActualCohort0928 PRIVATE /fp:precise)
else()
  target_compile_options(SpaceInfinityGinActualCohort0928 PRIVATE -ffp-contract=off -fno-fast-math)
endif()
"""
    return s
patch("CMakeLists.txt",cmake)
def test(s):
    s=replace(s,"mode!=7&&mode!=15&&mode!=23","mode!=23&&mode!=31&&mode!=39")
    s=replace(s,"mode==15?1:mode==23?2:0","mode==23?2:mode==31?3:4")
    s=replace(s,"gin_simd,gin_fallback\\n","gin_simd,gin_fallback,gin_cohort_groups,gin_cohort_reject\\n")
    # The reviewed new source contains only plain saw/square. Revoice scan
    # destinations explicitly in this fixture, not in factory assets or the
    # production engine. Preserve all other modulation and report every route.
    s=replace(s,'        set("osc1Blend",.75f);set("osc2Blend",.75f);',"""        set("osc1Blend",.75f);set("osc2Blend",.75f);
        juce::StringArray removedScanRoutes;
        for(int source=0;source<8;++source)for(int slot=0;slot<3;++slot){
            const auto id=source<4?SpaceInfinityProcessor::macroRouteId(source,slot,false):SpaceInfinityProcessor::modulationRouteId(source,slot,false);
            if(get(id)==23.f){removedScanRoutes.add(id);set(id,0);}
        }
        const int scanTargetA=p->flexibleTargetIndex("wavetableScan"),scanTargetB=p->flexibleTargetIndex("osc2WTPos");
        for(int source=0;source<11;++source)for(int slot=0;slot<16;++slot){
            const int target=p->flexibleSourceTarget(source,slot);
            if(target>=0&&(target==scanTargetA||target==scanTargetB)){
                removedScanRoutes.add(SpaceInfinityProcessor::flexibleTargetId(source,slot));
                p->assignFlexibleSource(source,slot,-1);
            }
        }
        std::cout<<"SCAN REVOICE "<<ci<<" routes "<<removedScanRoutes.joinIntoString(",").toStdString()<<std::endl;
""")
    s=replace(s,'inputHash+"\\n");','inputHash+"\\n"+juce::SHA256(state).toHexString()+"\\n"+removedScanRoutes.joinIntoString(",")+"\\n");')
    return s
patch("Tests/PadStackQuick0928.h",test)
print("Applied actual independent-note Gin source cohort with original A/B accumulator and frame bank continuation")
