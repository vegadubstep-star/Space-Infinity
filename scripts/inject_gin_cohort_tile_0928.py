"""CI-only actual serial full-rate note-cohort time tile. Apply after current
Gin tail and optional variable source injection. Original frame route retained.
No worker, dynamic allocation, added latency, lower rate, or altered note count.
Compact immutable current-age context plus original chronological state per
complete 8-note group, followed by original ascending-slot output per age.
"""
from pathlib import Path
import sys
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
def transform(s):
    s='#include <tuple>\n#include <optional>\n'+s
    # Separate exact and bounded tile arms, preserving original 5/6 reference.
    s=s.replace('diagnosticGinSource==4||diagnosticGinSource==6','diagnosticGinSource==4||diagnosticGinSource==6||diagnosticGinSource==8')
    s=once(s,'diagnosticGinSource==6?&diagnosticGinBank->tanhTable:nullptr,result',
             '(diagnosticGinSource==6||diagnosticGinSource==8)?&diagnosticGinBank->tanhTable:nullptr,result')
    start=s.index('void SpaceInfinityProcessor::renderBlock(')
    loop='    for(int s=0;s<b.getNumSamples();++s){\n'
    a=s.index(loop,start)+len(loop)
    prepEnd=s.index('#if defined(__x86_64__) || defined(_M_X64)\n        const infinity::postsoa::Controls postControls',a)
    prep=s[a:prepEnd]
    m=prep.index('        const bool midiDue=')
    n=prep.index('        lfoPhase+=',m)
    prep=prep[:m]+prep[n:]
    for line in ('        std::array<float,28> voiceModulation; // initialized only for voice-local routes\n',
                 '        infinity::LfoFrameMemo lfoMemo;\n',
                 '        infinity::SharedVoiceControls localControls;\n',
                 '        bool localControlsValid=false;\n'):
        assert prep.count(line)==1;prep=prep.replace(line,'')
    # Value snapshots of current controls. No borrowed temp/ramp memory.
    fields='scalar smoothedDetune melt airCoefficient airMix pinkMix freeWhite freeNoise lfoValues sharedMovingModulation preFilterDrive lfo live scanned character labLevel signatureStrength density detail pan board voiceStereo range voltageBlend wanderScale thermalScale voicePitchScale filterSpreadScale voiceLevelScale pulseDriftScale driftControls signatureOnlyDrift commonTiming circuitDrive warmthDrive warmthBias warmthCentre warmthScale bendRatio circuitCutoff circuitResonance fc weight fineSampleRatio shareControls controlInputs common shareCutoff commonCutoff sharedScan commonScanA commonScanB sharedSub commonSub sharedNoise commonNoise sourcePanGains inputColour legacyInputGain legacyInputNormalisation signatureAmpCurves signatureFilterCurves colour voltageColour tileRates'.split()
    bindings='\n'.join('        const auto& '+name+'=std::get<'+str(i)+'>(context);' for i,name in enumerate(fields))
    prepare='''
#if defined(__x86_64__) || defined(_M_X64)
    const auto prepareGinTileFrame=[&](int s){
'''+prep+'''
        std::array<std::array<double,8>,2> tileRates{};
        for(size_t osc=0;osc<2;++osc)
            std::copy_n(unisonRateRamps[osc].rates.data(),stackGeometry[osc].total,tileRates[osc].data());
        return std::make_tuple('''
    prepare=prepare+', '.join(fields)+''');
    };
    using GinTileFrame=decltype(prepareGinTileFrame(0));
    struct GinTileResult {float l=0,r=0,cutoff=0,resonance=0;double in=0,out=0;};
'''
    finishStart=s.index('        const auto finishVoice=',prepEnd)
    finishEnd=s.index('        std::array<padframe0928::Packet',finishStart)
    finish=s[finishStart:finishEnd]
    abStart=s.index('        const auto prepareGinAB=',finishEnd)
    abEnd=s.index('\n#endif\n        const auto consumePadPacket=',abStart)
    ab=s[abStart:abEnd]
    # Mode-specific output counters are inherited precisely from real frame route.
    noteStart=s.index('            if(localModulation&&!voiceSpecificLfos)voiceModulation=',s.index('        for(size_t workSlot=0;',abEnd))
    prefixEnd=s.index('            const double sampleCents=',noteStart)
    note=s[noteStart:prefixEnd]
    pitchStart=s.index('            const float pitchOffset=',prefixEnd)
    pitchEnd=s.index('            double playbackStep=',pitchStart)
    pitch=s[pitchStart:pitchEnd]
    synthStart=s.index('            const auto driftRatios=',pitchEnd)
    synthEnd=s.index('            const auto stack=[&]',synthStart)
    synth=s[synthStart:synthEnd]
    # Keep actual source frequency/drift/sub/foundation math. Warp==0 and no
    # scan dependency is a pre-tile proof: source A/B modulator exactly zero.
    readStart=synth.index('            const auto readWave=')
    subStart=synth.index('            float subModulator=0;',readStart)
    synth=synth[:readStart]+synth[subStart:]
    modStart=synth.index('            const auto readModulator=')
    deferred=synth.index('                auto& q=ginDeferred[voiceSlot];',modStart)
    synth=synth[:modStart]+'''            constexpr float sourceA=0.f,sourceB=0.f;
'''+synth[deferred:]
    # Remove only the original frame route guard + its final continue;
    # the tile guard proves the whole group qualifies at every age.
    synth=synth[:synth.index('                ginMask|=uint32_t(1)<<voiceSlot;continue;')]+'''
                results[voiceSlot].cutoff=voiceFc;results[voiceSlot].resonance=voiceRes;
'''
    # The existing guard makes this branch impossible; count and abort this
    # research tile instead of silently pretending parity. Never shipping.
    note=once(note,'if(v.released&&v.env<(v.musicalTail.active?.0003f:.0001f)){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}',
              'if(v.released&&v.env<(v.musicalTail.active?.0003f:.0001f)){++diagnosticGinCounts[10];return false;}')
    note=once(note,'            if(voiceMode==1&&!v.released){monoGlideValid=true;monoGlidePitch=v.pitch;monoGlideChannel=v.channel;monoGlideSource=v.source;}\n','')
    # synth-only path: original literal zero source semantics, no cold sample code.
    note=once(note,'            visualCutoff=voiceFc;visualResonance=voiceRes;\n','')
    note=(note+pitch+'            float raw=0,rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;\n'+synth).replace('v.source','tileVoiceSource')
    # Actual post-primary filter tail and post circuit for exactly one eight-note
    # group, per-note powers kept individually so original addition order holds.
    tailStart=s.index('                    float level[8];infinity::SecondaryFilter* secondaryState[8];',synthEnd)
    tailEnd=s.index('\n                }else for(size_t k=base;',tailStart)
    tail=s[tailStart:tailEnd]
    tail=once(tail,'if(matchFilter){filterInputPower+=result.inputPower[n];filterOutputPower+=result.outputPower[n];}',
               'if(matchFilter){results[k].in=result.inputPower[n];results[k].out=result.outputPower[n];}')
    # Source B combines with actual incoming A raw M/S.
    step='''
    const auto ginTileGroup=[&](const GinTileFrame& context,size_t base,std::array<GinTileResult,24>& results,infinity::gin0928::TilePhase& phaseA,infinity::gin0928::TilePhase& phaseB){
'''+bindings+'''
        constexpr int tileVoiceSource=0;
        const auto& unisonRates1=tileRates[0];const auto& unisonRates2=tileRates[1];
        const infinity::postsoa::Controls postControls(signatureStrength,density);
        std::array<float,28> voiceModulation;
        infinity::LfoFrameMemo lfoMemo;
        infinity::SharedVoiceControls localControls;
        bool localControlsValid=false;
        std::array<padframe0928::Packet,padframe0928::notes> framePackets;
        uint32_t padFrameMask=0;
        postFrame.mask=0;
'''+finish+ab+'''
        for(size_t voiceSlot=base;voiceSlot<base+8;++voiceSlot){
            auto& v=voices[voiceSlot];
'''+note+'''
        }
        infinity::gin0928::CohortLane a[8],b[8];
        for(size_t n=0;n<8;++n){
            const size_t k=base+n;auto& v=voices[k];auto& q=ginDeferred[k];
            a[n]={q.a,v.phaseA.data(),&diagnosticGinHint[k][0]};
            b[n]={q.b,v.phaseB.data(),&diagnosticGinHint[k][1]};
        }
        const bool bounded=diagnosticGinSource==8;
        const bool va=infinity::gin0928::eightNotesTile(*diagnosticGinBank,unisonRates1.data(),a,bounded,phaseA);
        const bool vb=infinity::gin0928::eightNotesTile(*diagnosticGinBank,unisonRates2.data(),b,bounded,phaseB);
        if(!va)infinity::gin0928::flushTilePhase(phaseA,a);
        if(!vb)infinity::gin0928::flushTilePhase(phaseB,b);
        diagnosticGinCounts[4]+=uint64_t(va)+uint64_t(vb);
        diagnosticGinCounts[5]+=uint64_t(!va)+uint64_t(!vb);
        for(size_t n=0;n<8;++n)prepareGinAB(base+n,a[n],b[n],va,vb);
        infinity::gin0928::tail::meltEight(framePackets.data(),base,melt,bounded?&diagnosticGinBank->tanhTable:nullptr);
        for(size_t n=0;n<8;++n){
            const auto& packet=framePackets[base+n];
            if(melt>0&&packet.voiceGain1>1.e-6f&&packet.voiceGain2>1.e-6f)++diagnosticGinCounts[6];
            consumeGinRest(base+n,true);
        }
        for(size_t k=base;k<base+8;++k)padFrameBank.acquire(k,voices[k]);
        padframe0928::runEight(padFrameBank,framePackets.data(),base,filterMode,signatureCoefficients,inputColour,{character,warmthDrive,warmthBias,warmthCentre,warmthScale},preFilterDrive>0,bounded?&diagnosticGinBank->tanhTable:nullptr);
        if(diagnosticCountPadTables)++diagnosticPadFrameGroups;
'''+tail+'''
        infinity::postsoa::vectorBank(postVoiceBank,postFrame,postControls,signatureCoefficients);
        for(size_t k=base;k<base+8;++k){
            auto& v=voices[k];finishVoice(v,postFrame.audio[2*k],postFrame.audio[2*k+1]);
            results[k].l=v.lastL;results[k].r=v.lastR;
        }
        return true;
    };
'''
    outStart=s.index('        const float matched=studioFlow?filterLevelMatch.process',tailEnd)
    outEnd=s.index('\n    }\n#if defined(__x86_64__) || defined(_M_X64)\n    for(size_t k=0;k<padframe0928::notes;',outStart)
    out=s[outStart:outEnd]
    helper='''
    constexpr int ginTileCapacity=32;
    // Every dependency evaluated before mutating shared frame state. No MIDI
    // inside the tile, no per-note source scan, no partial/gapped bank, no
    // release pressure fade. Prove no ordinary retirement during this window.
    bool ginNoScanRoutes=scanRouteCounts[0]==0&&scanRouteCounts[1]==0&&modulation[23]==0.f;
    for(size_t src=0;src<4;++src)for(size_t k=0;k<timeRouteCount[src];++k)
        if(timeRoutes[src][k].target==23)ginNoScanRoutes=false;
    const auto ginTileLength=[&](int s){
        if(diagnosticGinSource<7||!ginBlock||!useAvx2Saw||!diagnosticPadFrameBank||!voiced||!refined||!stereoFilters||
           filterMode<0||filterMode>4||voiceMode!=0||source!=0||limitReleaseWork||!declick||
           !sharedUnison||!ginNoScanRoutes||wtSpread[0]!=0.f||wtSpread[1]!=0.f||
           stackGeometry[0].total!=unison1||stackGeometry[1].total!=unison2||
           scanTargets[0]!=0.f||scanTargets[1]!=0.f||tableScanSmoothing[0].isSmoothing()||tableScanSmoothing[1].isSmoothing()||
           signatureAmount.isSmoothing()||signatureAmount.getCurrentValue()<=0.f||
           voiceWork.count<8||voiceWork.count%8||voiceWork.indices[0]%8||
           voiceWork.indices[voiceWork.count-1]+1-voiceWork.indices[0]!=voiceWork.count||
           !std::isfinite(sr)||sr<=0.)return 0;
        const int end=msg==inputMidi.end()?b.getNumSamples():std::min(b.getNumSamples(),(*msg).samplePosition);
        const int n=std::min(ginTileCapacity,end-s);if(n<4)return 0;
        for(size_t k=0;k<voiceWork.count;++k){
            const auto& v=voices[voiceWork.indices[k]];
            if(!v.active||v.source!=0||v.retireRemaining>0||v.pressureFade>0)return 0;
            if(v.released){
                const auto& t=v.musicalTail;
                if(!t.active||!std::isfinite(t.remaining)||!std::isfinite(t.step)||!std::isfinite(t.start)||
                   !std::isfinite(t.curve)||t.step<0.||t.remaining<0.||t.remaining>1.||
                   t.curve<.15f||t.curve>.90f||t.start<=0.f)return 0;
                const double step=std::max(t.step,1./std::max(1.,double(.0015f)*sr));
                const double remaining=t.remaining-double(n)*step-1.e-9;
                if(remaining<=0.||double(t.start)*remaining*remaining*(1.-double(t.curve))<=.00031)return 0;
            }
        }
        return n;
    };
    const auto finishGinTileFrame=[&](int s,const GinTileFrame& context,const std::array<GinTileResult,24>& results){
'''+bindings+'''
        float out=0.f,side=0.f;double filterInputPower=0.,filterOutputPower=0.;
        for(size_t k=0;k<voiceWork.count;++k){
            const auto& r=results[voiceWork.indices[k]];
            out+=(r.l+r.r)*.5f;side+=(r.l-r.r)*.5f;
            filterInputPower+=r.in;filterOutputPower+=r.out;
            visualCutoff=r.cutoff;visualResonance=r.resonance;
        }
'''+out+'''
    };
#endif
'''
    branch='''
#if defined(__x86_64__) || defined(_M_X64)
        if(const int n=ginTileLength(s);n>0){
            std::array<std::optional<GinTileFrame>,ginTileCapacity> frames;
            std::array<std::array<GinTileResult,24>,ginTileCapacity> results{};
            for(int j=0;j<n;++j)frames[size_t(j)].emplace(prepareGinTileFrame(s+j));
            const size_t first=voiceWork.indices[0],last=first+voiceWork.count;
            bool eventFree=true;
            size_t released=0;
            for(size_t k=first;k<last;++k)released+=size_t(voices[k].released);
            for(size_t base=first;base<last&&eventFree;base+=8){
                infinity::gin0928::TilePhase phaseA,phaseB;
                for(int j=0;j<n&&eventFree;++j)
                    eventFree=ginTileGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB);
                infinity::gin0928::CohortLane a[8]{},b[8]{};
                for(size_t k=0;k<8;++k){a[k].phase=voices[base+k].phaseA.data();b[k].phase=voices[base+k].phaseB.data();}
                infinity::gin0928::flushTilePhase(phaseA,a);
                infinity::gin0928::flushTilePhase(phaseB,b);
            }
            if(eventFree){
                for(int j=0;j<n;++j)finishGinTileFrame(s+j,*frames[size_t(j)],results[size_t(j)]);
                ++diagnosticGinCounts[8];diagnosticGinCounts[9]+=uint64_t(n)*voiceWork.count;
                if(voiceWork.count==24&&released==16)diagnosticGinCounts[11]+=uint64_t(n);
            }else{
                // This is a scoped diagnostic invariant failure, not a shipping
                // fallback. No parity/CPU qualification is allowed. All
                // authoritative resident phases have already been restored.
                for(int j=0;j<n;++j)left[s+j]=right[s+j]=0.f;
            }
            s+=n-1;continue;
        }
#endif
'''
    s=s[:a-len(loop)]+prepare+step+helper+loop+branch+s[a:]
    return s
def patch_tree(root):
    p=root/'Source/PluginProcessor.cpp';p.write_text(transform(p.read_text()))
    p=root/'Source/PluginProcessor.h';s=p.read_text()
    s=once(s,'std::array<uint64_t,8> ginSourceCountsForTesting','std::array<uint64_t,12> ginSourceCountsForTesting')
    s=once(s,'std::array<uint64_t,8> diagnosticGinCounts','std::array<uint64_t,12> diagnosticGinCounts')
    p.write_text(s)
    p=root/'Tests/PadStackQuick0928.h';s=p.read_text()
    s=once(s,'mode!=31&&mode!=39&&mode!=47&&mode!=55','mode!=47&&mode!=55&&mode!=63&&mode!=71')
    s=once(s,'mode==31?3:mode==39?4:mode==47?5:6','mode==47?5:mode==55?6:mode==63?7:8')
    s=once(s,'gin_melt_ages,gin_tail_groups\\n','gin_melt_ages,gin_tail_groups,gin_tile_calls,gin_tile_note_ages,gin_tile_invariant_failures,gin_tile_full_ages\\n')
    p.write_text(s)
if __name__=='__main__':
    patch_tree(Path(sys.argv[1]) if len(sys.argv)>1 else Path('native-vst3'))
    print('Applied serial independent eight-note tile with bounded MIDI-free contexts and resident active phases')
