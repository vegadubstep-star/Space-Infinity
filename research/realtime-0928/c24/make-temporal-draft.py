from pathlib import Path
import difflib
p=Path('../../candidate23/packet/PluginProcessor.pipeline-draft.cpp')
orig=p.read_text(); s=orig
guard='defined(INFINITY_C24_TEMPORAL_RESEARCH) && defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH) && (defined(__x86_64__) || defined(_M_X64))'
s=s.replace('#include "PositivePair23.h"','#include "PositivePair23.h"\n#if '+guard+'\n#include "FrameTile24.h"\n#endif',1)
# Keep the original source entirely in the non-experimental preprocessor branch.
anchor='    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);'
assert s.count(anchor)==1
s=s.replace(anchor,'''#if '''+guard+'''
    using TileStage=infinity::tile24::Stage;
    using TileWork=infinity::tile24::Work;
    using TileNote=infinity::tile23::PreparedPositivePair;
    struct CapturedFrame {
        infinity::RenderScalarFrame scalar;
        decltype(captureRenderFrame(0,scalarFrame.next(readScalarFrame))) control;
        float white,noise;
    };
    infinity::tile24::Tile<TileNote> temporalTile;
    std::array<std::optional<CapturedFrame>,8> tileFrames;
    std::array<infinity::tile23::PositiveStackView,2> tileStackBank{};
    std::array<infinity::tile23::OscPostControls,2> tilePostControls{};
    // Called only while scalar controls and ratio tables are settled.
    // Bank pointers refer to immutable builtin mip storage and stable ratios.
    const auto renderTileRun=[&](size_t slot,int count,TileNote* notes,int){
        auto& v=voices[slot];
        infinity::tile23::renderPreparedPair(v,count,tileStackBank,notes,
            [&](size_t osc,int,TileNote& item,float before,float beforeSide){
                auto& d=item.post;
                v.priorWarpMod[osc]=0.f;v.priorWarpAmount[osc]=item.amount[osc];
                v.priorWarpSpread[osc]=manualUnison?warpSpread[osc]:0;v.priorWarpMode[osc]=0;
                if(osc==0)infinity::tile23::finishA(v,d.raw,d.rawSide,d.bypass,d.bypassSide,
                    before,beforeSide,d.voiceSignature,d.voiceGain1,item.width[0],item.freq,true,
                    tilePostControls[0],sourcePanGains[0],signatureCoefficients);
                else infinity::tile23::finishB(v,d.raw,d.rawSide,d.bypass,d.bypassSide,
                    before,beforeSide,d.voiceSignature,d.voiceGain2,item.width[1],item.freq,
                    tilePostControls[1],sourcePanGains[1],signatureCoefficients);
            });
    };
    const auto beginFrame=[&](int s){
#else
    for(int s=0;s<b.getNumSamples();++s){
#endif
        const auto& scalar=scalarFrame.next(readScalarFrame);''',1)
anchor='        const auto frameValues=captureRenderFrame(s,scalar);\n        const auto& lfoValues=std::get<0>(frameValues);'
assert s.count(anchor)==1
s=s.replace(anchor,'''        const auto frameValues=captureRenderFrame(s,scalar);
#if '''+guard+'''
        return CapturedFrame{scalar,frameValues,freeWhite,freeNoise};
    };
    const auto frameCore=[&](int s,const CapturedFrame& captured,TileStage stage,int k){
        const auto& scalar=captured.scalar;
        const auto& frameValues=captured.control;
        const float smoothedDetune=scalar.detune,melt=scalar.melt;
        const float airCoefficient=scalar.airCoefficient,airMix=scalar.airMix,pinkMix=scalar.pinkMix;
        const float freeWhite=captured.white,freeNoise=captured.noise;
#endif
        const auto& lfoValues=std::get<0>(frameValues);''',1)
# Store bank views only on prepare frames; global fixed controls required.
anchor='''        }
#endif
#endif
#endif
        // Prepare one note through the envelope'''
assert s.count(anchor)==1
s=s.replace(anchor,'''        }
#if '''+guard+'''
        if(stage==TileStage::prepare&&adjacentPairFrame){
            tileStackBank=adjacentPairBank;
            tilePostControls=oscillatorPostControls;
        }
#endif
#endif
#endif
#endif
        // Prepare one note through the envelope''',1)
# Replay bypasses every prepare stage and consumes captured records in original ascending slot order.
a='''        for(size_t workSlot=0;workSlot<voiceWork.count;){
            const auto voiceSlot=voiceWork.indices[workSlot];
            auto& v=voices[voiceSlot];'''
assert s.count(a)==1
s=s.replace(a,a+'''
#if '''+guard+'''
            if(stage==TileStage::replay){
                ++workSlot;
                const auto status=temporalTile.work[voiceSlot][size_t(k)];
                if(status==TileWork::retire){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}
                if(status==TileWork::tail){
                    const float t=float(v.retireRemaining)/v.retireLength;
                    const float fade=.5f-.5f*std::cos(juce::MathConstants<float>::pi*t);
                    v.lastL=v.tailL*fade;v.lastR=v.tailR*fade;
                    sumVoice(voiceSlot,v.lastL,v.lastR);--v.retireRemaining;continue;
                }
                // All pairs are consumed before replay; retained records
                // hold the original envelope, sub and tail snapshots.
                jassert(status==TileWork::ready);
                if(status==TileWork::ready)finishNote(voiceSlot,v,temporalTile.notes[voiceSlot][size_t(k)].post,sharedMovingModulation);
                continue;
            }
#endif''',1)
a='''            if(v.retireRemaining>0){const float t=float(v.retireRemaining)/v.retireLength;'''
assert s.count(a)==1
s=s.replace(a,'''#if '''+guard+'''
            if(stage==TileStage::prepare&&v.retireRemaining>0){temporalTile.mark(voiceSlot,k,TileWork::tail);continue;}
#endif
'''+a,1)
a='''            if(!prepareNote(voiceSlot,v,setup)){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}'''
assert s.count(a)==1
s=s.replace(a,'''            if(!prepareNote(voiceSlot,v,setup)){
#if '''+guard+'''
                // The tile stops at this frame; prior outputs must be
                // committed before retireVoice captures their lastL/R.
                if(stage==TileStage::prepare){temporalTile.mark(voiceSlot,k,TileWork::retire);continue;}
#endif
                retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;
            }''',1)
# Pair fallback flushes just this note's earlier oscillator work. Prefix is independent of phase under warp=0.
a='''            if(packetTableFrame&&preparePositivePair'''
assert s.count(a)==1
s=s.replace(a,'''#if '''+guard+'''
            if(stage==TileStage::prepare){
                auto& item=temporalTile.notes[voiceSlot][size_t(k)];
                if(adjacentPairFrame&&preparePositivePair(v,voiceSlot,setup,synth,raw,rawSide,rawSub,bypass,bypassSide,foundation,levelForVoice,item)){
                    temporalTile.mark(voiceSlot,k,TileWork::pendingPair);
                    continue;
                }
                // Never roll back or repeat envelope/phase work. A failed
                // per-note pair guard falls through to the exact original
                // scalar/general oscillator path on committed phases.
                temporalTile.flush(voiceSlot,k,renderTileRun);
            }else
#endif
            if(packetTableFrame&&preparePositivePair''',1)
# Immediate one-frame C23 dispatch is left unmodified except mode gating. A C24 fallback must use the original kernel.
a='''#if defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH)
            if(adjacentPairFrame){
                PendingTableNote item;'''
assert s.count(a)==1
s=s.replace(a,'''#if defined(INFINITY_C23_POSITIVE_PAIR_RESEARCH) && !('''+guard+''')
            if(adjacentPairFrame){
                PendingTableNote item;''',1)
# Capture post data for fallback (normal stack just ran) rather than advancing filter/VCA too early.
a='''            finishNote(voiceSlot,v,{raw,rawSide,rawSub,bypass,bypassSide,foundation,voiceGain1,voiceGain2,
                voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG,v.env,v.subEnvelope,v.musicalTail.active},movingModulation);'''
assert s.count(a)==1
s=s.replace(a,'''            const NotePostData continuation{raw,rawSide,rawSub,bypass,bypassSide,foundation,voiceGain1,voiceGain2,
                voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG,v.env,v.subEnvelope,v.musicalTail.active};
#if '''+guard+'''
            if(stage==TileStage::prepare){
                temporalTile.notes[voiceSlot][size_t(k)].post=continuation;
                temporalTile.mark(voiceSlot,k,TileWork::ready);continue;
            }
#endif
            finishNote(voiceSlot,v,continuation,movingModulation);''',1)
a='''        if(memoFilterCoefficients)candidate16MemoShares+=filterCoefficientMemo.shares;'''
assert s.count(a)==1
s=s.replace(a,a+'''
#if '''+guard+'''
        if(stage==TileStage::prepare)return;
#endif''',1)
# End normal frame, then invoke tile only on tightly bounded safe spans.
a='''    }
    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase'''
assert s.count(a)==1
s=s.replace(a,'''#if '''+guard+'''
    };
    // First implementation only has a proven dependency graph for the
    // default synth-only topology. This is an opt-in research build; the
    // existing full scalar/ARM/sample/warp/modulated routes stay intact.
    const auto temporalEligible=[&](int s){
        if constexpr(!SynthOnly)return false;
        if(s==0||b.getNumSamples()-s<8||!staticNoteControls||!sharedUnison||!cleanVco||
            !useAvx2Saw||!voiced||source!=0||voiceMode!=0||warp1!=0||warp2!=0||
            !declick||limitReleaseWork||sparseAny||matchFilter||filterMode<0||filterMode>4||
            stackGeometry[0].total!=16||stackGeometry[1].total!=16||
            unison1<=1||unison2<=1||packedMode>=2||
            !unisonRateRamps[0].settled()||!unisonRateRamps[1].settled()||
            scanRouteCounts[0]!=0||scanRouteCounts[1]!=0||
            (manualUnison&&(wtSpread[0]!=0||wtSpread[1]!=0))||
            voiceWork.count<8||voiceWork.indices[voiceWork.count-1]+1-voiceWork.indices[0]!=voiceWork.count)
            return false;
        if(msg!=inputMidi.end()&&(*msg).samplePosition<s+8)return false;
        // Scalar snapshot is fixed; no smoother is advanced by next().
        const auto& scalar=scalarFrame.next(readScalarFrame);
        if(!(scalar.signature>0.f)||scalar.character!=0.f||
           ((studioFlow||declick)&&!originalSample?juce::jlimit(0.f,1.f,scalar.inputDrive+inputDriveModulation):inputDriveTarget)!=0.f)
            return false;
        const auto supported=[](int shape){return shape==0||shape==3||(shape>=10&&shape<30)||shape>=31;};
        if(!supported(wave)||!supported(secondWave))return false;
        for(size_t k=0;k<voiceWork.count;++k){
            const auto& v=voices[voiceWork.indices[k]];
            if(v.source!=0||v.pressureFade>0||
                (!v.active&&v.retireRemaining<=0)||(v.retireRemaining>0&&v.retireRemaining<8))return false;
        }
        return true;
    };
    for(int s=0;s<b.getNumSamples();){
        if(!temporalEligible(s)){const auto frame=beginFrame(s);frameCore(s,frame,TileStage::immediate,0);++s;continue;}
        temporalTile.reset();
        int count=0;
        for(;count<8;){
            const int t=s+count;
            tileFrames[size_t(count)].emplace(beginFrame(t));
            frameCore(t,*tileFrames[size_t(count)],TileStage::prepare,count);
            ++count;
            if(temporalTile.stop)break;
        }
        temporalTile.flushAll(count,renderTileRun);
        for(int k=0;k<count;++k)frameCore(s+k,*tileFrames[size_t(k)],TileStage::replay,k);
        s+=count;
    }
#else
    }
#endif
    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase''',1)
Path('PluginProcessor.temporal-draft.cpp').write_text(s)
Path('temporal-draft.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
