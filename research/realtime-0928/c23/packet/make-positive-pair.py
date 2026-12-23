from pathlib import Path
import difflib
orig=Path('PluginProcessor.osc-post-draft.cpp').read_text()
s=orig.replace('#include "OscPost23.h"','#include "OscPost23.h"\n#include "PositivePair23.h"')
a=s.index('        struct PendingTableNote {')
b=s.index('        std::array<PendingTableNote,24>',a)
s=s[:a]+'        using PendingTableNote=infinity::tile23::PreparedPositivePair;\n'+s[b:]
s=s.replace('const bool packetTableFrame=packedMode==4&&packedTableBank!=nullptr&&batchPost','''const bool pairDispatchRequested=(packedMode==4&&packedTableBank!=nullptr)
#if defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH)
            ||(packedMode<2&&useAvx2Saw)
#endif
            ;
        const bool positivePairFrame=pairDispatchRequested&&batchPost''',1)
anchor='            std::isfinite(commonScanA)&&std::isfinite(commonScanB);'
assert s.count(anchor)==1
s=s.replace(anchor,anchor+'''
        const bool packetTableFrame=packedMode==4&&packedTableBank!=nullptr&&positivePairFrame;
#if defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH)
        const bool adjacentPairFrame=packedMode<2&&positivePairFrame&&useAvx2Saw;
        std::array<infinity::tile23::PositiveStackView,2> adjacentPairBank{};
        if(adjacentPairFrame)for(size_t osc=0;osc<2;++osc){
            const auto& ratios=osc==0?unisonRates1:unisonRates2;
            const auto& geometry=stackGeometry[osc];
            const int shape=osc==0?wave:secondWave;
            adjacentPairBank[osc]={ratios.data(),unisonRateRamps[osc].logarithms.data(),geometry.weights.data(),
                geometry.stereoSpread.data(),infinity::BuiltinFrameRead::prepare(builtinMipBank().data(),
                    shape>30?shape-1:shape,osc==0?commonScanA:commonScanB),packetSaw[osc]};
        }
#endif''')
a=s.index('            if(packetTableFrame&&')
b=s.index('            const float beforeA=raw,beforeSideA=rawSide;',a)
old=s[a:b]
# Keep exact eligibility/weight/LOD/noise logic, extracted into frame helper.
p=old[:old.rfind('#endif')].rstrip()
p=p.replace('if(packetTableFrame&&','if(',1)
p=p.replace('                    auto& item=tableNotes[tableCount++];\n','')
p=p.replace('                    continue;','                    return true;')
p+='\n            return false;\n'
aliases=['voiceDetune','voiceGain1','voiceGain2','voiceWidth1','voiceWidth2','movingModulation','filterEnv','layerGainA','layerGainB','voiceSubLevel','voiceSignature','voiceFc','voiceRes','voiceOnePole','voiceG']
helper='''#if defined(__x86_64__) || defined(_M_X64)
        const auto preparePositivePair=[&](Voice& v,size_t voiceSlot,const NoteSetup& setup,const SynthPrefix& synth,
            float raw,float rawSide,float rawSub,float bypass,float bypassSide,float foundation,const auto& levelForVoice,
            PendingTableNote& item){
'''+''.join('            const auto& '+x+'=setup.'+x+';\n' for x in aliases)+'''
            const auto [freq,driftA,driftB,scanA,scanB,sourceA,sourceB]=synth;
            (void)sourceA;(void)sourceB;
'''+p+'''        };
#endif
'''
anchor='        for(size_t workSlot=0;workSlot<voiceWork.count;)'
assert s.count(anchor)==1
# Existing outer x86 guard remains. Experimental one-frame dispatch is
# deliberately disabled unless explicit compile-time research option used.
new='''            if(packetTableFrame&&preparePositivePair(v,voiceSlot,setup,synth,raw,rawSide,rawSub,bypass,bypassSide,foundation,
                levelForVoice,tableNotes[tableCount])){++tableCount;continue;}
#if defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH)
            if(adjacentPairFrame){
                PendingTableNote item;
                if(preparePositivePair(v,voiceSlot,setup,synth,raw,rawSide,rawSub,bypass,bypassSide,foundation,levelForVoice,item)){
                    infinity::tile23::renderPreparedPair(v,1,adjacentPairBank,&item,
                        [&](size_t osc,int,PendingTableNote& prepared,float prior,float priorSide){
                            auto& data=prepared.post;
                            v.priorWarpMod[osc]=0.f;v.priorWarpAmount[osc]=prepared.amount[osc];
                            v.priorWarpSpread[osc]=manualUnison?warpSpread[osc]:0;v.priorWarpMode[osc]=0;
                            if(osc==0)finishOscA(v,data.raw,data.rawSide,data.bypass,data.bypassSide,prior,priorSide,
                                data.voiceSignature,data.voiceGain1,prepared.width[0],prepared.freq);
                            else finishOscB(v,data.raw,data.rawSide,data.bypass,data.bypassSide,prior,priorSide,
                                data.voiceSignature,data.voiceGain2,prepared.width[1],prepared.freq);
                        });
                    finishNote(voiceSlot,v,item.post,movingModulation);
                    continue;
                }
            }
#endif
#endif
'''
s=s[:a]+new+s[b:]
s=s.replace(anchor,helper+anchor)
Path('PluginProcessor.positive-pair-draft.cpp').write_text(s)
Path('positive-pair-draft.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
