"""Guarded actual chronological resident control state only, mode 119 vs 71.
Apply after the prefix injector, NOT the rejected packed-cutoff injector.
"""
from pathlib import Path
import sys

def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a[:100])
    return s.replace(a,b,1)

def transform(s):
    a=s.index('    const auto ginTilePrepare=')
    b=s.index('    const auto ginPrefixGroup=',a)
    old=s[a:b]
    bindings=old[old.index('        const auto& scalar='):old.index('        auto& voiceModulation=')]
    early=old[old.index('        auto& voiceModulation='):old.index('            const float filterEnv=')]
    body=old[old.index('            const float voiceRes='):old.index('            if(v.released&&declick&&')]
    # No stale noteSeconds read: scalar mirror of prior age retained, the
    # authoritative resident step advances it exactly once.
    body=once(body,'            v.noteSeconds+=1/sr;\n','')
    pitch=old[old.index('            const float pitchOffset='):old.index('            float raw=0,rawSide')]
    late=old[old.index('            const bool shareFoundation='):]
    late=once(late,'            v.idleRateA=freq*tune1*driftA/sr;v.idleRateB=freq*tune2*driftB/sr;','            v.idleRateA=o.rateA;v.idleRateB=o.rateB;')
    late=once(late,'q.a.baseRate=freq*tune1*driftA/sr;','q.a.baseRate=o.rateA;')
    late=once(late,'q.b.baseRate=freq*tune2*driftB*','q.b.baseRate=freq*tune2*o.ratioB*')
    pieces='''    using GinResidentLane=infinity::gin0928::resident_bridge::Lane;
    using GinResidentFrame=infinity::gin0928::resident_bridge::Frame;
    using GinResidentOutput=infinity::gin0928::resident_bridge::Output;
    using GinResidentWorkspace=infinity::gin0928::resident_bridge::Workspace;
    struct GinResidentLocal {
        std::array<float,3> lfo;
        float motion5,motion10,motion11,motion26,motion27;
        float voiceSignature,voiceSubLevel,voiceRes,voiceDetune,baseGain1,baseGain2;
        float layerGainA,layerGainB,voiceGain1,voiceGain2,voiceWidth1,voiceWidth2;
    };
    const auto ginResidentEarly=[&](const GinTileFrame& context,size_t voiceSlot,size_t n,
                                    GinAgeControlMemo& memo,GinResidentLocal& saved,GinResidentFrame& frame){
'''+bindings+early+body+pitch+'''        // Curved envelope eligibility is proved before any resident advance.
        // Prepared and moving duration paths are both exact original formulas.
        frame.filterTimes[n]=usePreparedKinetics?kinetics.filter:infinity::AnalogueEnvelope::PreparedTimes::make(
            sr,juce::jmin(filterScale,filterA*timing),filterD*timing,juce::jmin(filterScale,filterR*timing),filterHold*timing);
        frame.ampTimes[n]=usePreparedKinetics?(localAttackNeeded?kinetics.ampWithAttack(voiceHasSub,voiceAttack,ampScale,sr):kinetics.amp[size_t(voiceHasSub)]):
            infinity::AnalogueEnvelope::PreparedTimes::make(sr,juce::jmin(ampScale,voiceAttack*timing),
                juce::jlimit(.005f,8.f,float(1.0/(voiceDecayStep*sr))*timing),juce::jmin(ampScale,voiceRelease*timing),ampHold*timing);
        frame.tailSeconds[n]=usePreparedKinetics?kinetics.tailRelease[size_t(voiceHasSub)]:juce::jmax(voiceHasSub?.006f:.0015f,juce::jmin(ampScale,voiceRelease*timing));
        frame.sustain[n]=voiceSustain;frame.motion[n]=movingModulation[1];frame.motion25[n]=movingModulation[25];frame.pitchOffset[n]=pitchOffset;
        if(v.released)frame.released|=1u<<n;
        saved={voiceLfoValues,movingModulation[5],movingModulation[10],movingModulation[11],movingModulation[26],movingModulation[27],
            voiceSignature,voiceSubLevel,voiceRes,voiceDetune,baseGain1,baseGain2,layerGainA,layerGainB,voiceGain1,voiceGain2,voiceWidth1,voiceWidth2};
    };
    const auto ginResidentLate=[&](const GinTileFrame& context,size_t voiceSlot,std::array<GinTileResult,24>& results,
                                  GinAgeNote& prepared,const GinResidentLocal& saved,const GinResidentOutput& o){
'''+bindings+'''        auto& v=voices[voiceSlot];
        const auto& voiceLfoValues=saved.lfo;
        const float voiceSignature=saved.voiceSignature,voiceSubLevel=saved.voiceSubLevel,voiceRes=saved.voiceRes,voiceDetune=saved.voiceDetune;
        const float baseGain1=saved.baseGain1,baseGain2=saved.baseGain2,layerGainA=saved.layerGainA,layerGainB=saved.layerGainB;
        const float voiceGain1=saved.voiceGain1,voiceGain2=saved.voiceGain2,voiceWidth1=saved.voiceWidth1,voiceWidth2=saved.voiceWidth2;
        const float voiceFc=o.fc,voiceOnePole=o.pole,filterEnv=o.filterEnv;
        const double voiceG=o.g,freq=o.freq;
        // Only age-local scalar values needed by unchanged code and the next
        // age's original LFO graph. Full envelope/filter/pitch/drift state
        // stays resident until the tile is flushed.
        v.env=o.env;v.noteSeconds=o.noteSeconds;v.curvedAmp.stage=o.ampStage;
        if(v.released&&v.env<(o.tailActive?.0003f:.0001f)){++diagnosticGinCounts[10];return false;}
        const auto levelForVoice=[&](int which,float base){float value=base;for(int i=0;i<levelRouteCounts[size_t(which)];++i){const auto& route=levelRoutes[size_t(which)][size_t(i)];if(!route.enabled)continue;const float src=route.source==9?v.env:voiceLfoValues[size_t(route.source-3)];value+=route.depth*(route.bipolar?2*src-1:src);}return juce::jlimit(0.f,1.f,value);};
        float raw=0,rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;
'''+late
    for n in (5,10,11,26,27):
        # Only late block uses these saved values; early remains original.
        start=pieces.index('    const auto ginResidentLate=')
        pieces=pieces[:start]+pieces[start:].replace(f'movingModulation[{n}]',f'saved.motion{n}')
    assert 'movingModulation[' not in pieces[pieces.index('    const auto ginResidentLate='):]
    # Slot ownership: only at group boundary; exact cutoff cache not contaminated.
    pieces+='''    const auto ginResidentBegin=[&](GinResidentWorkspace& workspace,size_t base){
        GinResidentLane lanes[8];
        for(size_t n=0;n<8;++n){
            const auto& v=voices[base+n];auto& x=lanes[n];
            x.filter=v.curvedFilter;x.amp=v.curvedAmp;x.tail=v.musicalTail;x.coeff=v.filterCoefficients;x.drift=v.drift;x.cutoffCache=v.cutoffRatio;
            x.env=v.env;x.smooth=v.smoothFc;x.cal=v.calibration.cutoff;x.velocity=v.velocity;x.tuneA=v.calibration.tuneA;x.tuneB=v.calibration.tuneB;
            x.life=v.lifePhase;x.noteSeconds=v.noteSeconds;x.pitch=v.pitch;x.note=v.note;x.glide=v.glideProgress;x.glideStart=v.glideStart;
            x.exponent=v.cachedPitchExponent;x.pitchRatio=v.cachedPitchRatio;x.rateA=v.idleRateA;x.rateB=v.idleRateB;
        }
        infinity::gin0928::resident_bridge::begin(workspace,lanes);
    };
    const auto ginResidentFinish=[&](GinResidentWorkspace& workspace,size_t base){
        GinResidentLane lanes[8];
        infinity::gin0928::resident_bridge::finish(workspace,lanes);
        for(size_t n=0;n<8;++n){
            auto& v=voices[base+n];const auto& x=lanes[n];
            v.curvedFilter=x.filter;v.curvedAmp=x.amp;v.musicalTail=x.tail;v.filterCoefficients=x.coeff;v.drift=x.drift;v.cutoffRatio=x.cutoffCache;
            v.env=x.env;v.smoothFc=x.smooth;v.lifePhase=x.life;v.noteSeconds=x.noteSeconds;v.pitch=x.pitch;v.glideProgress=x.glide;
            v.cachedPitchExponent=x.exponent;v.cachedPitchRatio=x.pitchRatio;v.idleRateA=x.rateA;v.idleRateB=x.rateB;
        }
    };
'''
    s=s[:b]+pieces+s[b:]
    i=s.index('    constexpr int ginTileCapacity=')
    group='''    const auto ginResidentGroup=[&](const GinTileFrame& context,size_t base,std::array<GinTileResult,24>& results,
                                    infinity::gin0928::TilePhase& phaseA,infinity::gin0928::TilePhase& phaseB,
                                    GinResidentWorkspace& workspace,bool full){
'''+bindings+'''        GinResidentFrame frame{};
        frame.c={fc,float(sr*.4),declick?cutoffSmoothing:1.f,soundLife,filterAmount,filterVelocity,modernExpression?1.f:.5f,character,detail[2],filterSpreadScale,filterKeyTrack,upgraded};
        frame.sr=sr;frame.glideSeconds=glideSeconds;frame.glideStep=glideStep;frame.concertPitch=concertPitch;frame.bendRatio=bendRatio;
        frame.tune1=tune1;frame.tune2=tune2;frame.drift=driftControls;frame.board=board;frame.signature=signatureStrength;
        frame.filterS=filterS;frame.driftSlew=driftSlew;frame.driftInterval=driftInterval;frame.mode=filterMode;frame.stereo=stereoFilters;
        frame.static25=modulation[25];
        for(size_t k=0;k<3;++k){frame.ampCurves[k]=signatureAmpCurves[k];frame.filterCurves[k]=signatureFilterCurves[k];}
        const bool profilePrefix=diagnosticCountPadTables&&(diagnosticGinCounts[8]%16==0);
        const auto stamp=profilePrefix?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
        GinAgeControlMemo memo;GinResidentLocal locals[8];GinResidentOutput output[8];GinAgeGroup ageNotes;
        for(size_t n=0;n<8;++n)ginResidentEarly(context,base+n,n,memo,locals[n],frame);
        infinity::gin0928::resident_bridge::step(workspace,frame,output);
        for(size_t n=0;n<8;++n){
            const auto& o=output[n];
            if(!std::isfinite(o.env)||!std::isfinite(o.fc)||!std::isfinite(o.pole)||!std::isfinite(o.g)||
               !std::isfinite(o.freq)||!std::isfinite(o.rateA)||!std::isfinite(o.rateB)||!std::isfinite(o.ratioB)||
               !std::isfinite(o.filterEnv)){++diagnosticGinCounts[21];++diagnosticGinCounts[10];return false;}
        }
        for(size_t n=0;n<8;++n)if(!ginResidentLate(context,base+n,results,ageNotes[n],locals[n],output[n]))return false;
        ++diagnosticGinCounts[19];if(full)++diagnosticGinCounts[22];
        if(profilePrefix)diagnosticGinCounts[13]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-stamp).count());
        return ginPrefixGroup(context,base,results,phaseA,phaseB,&ageNotes);
    };
'''
    s=s[:i]+group+s[i:]
    s=once(s,'''                if(diagnosticGinSource>=9){
                    std::array<GinAgeGroup,ginTileCapacity> ageNotes;''','''                // Choose before changing any resident or canonical note state.
                // Unsupported envelopes, shared cutoff, etc. use the complete
                // original same-rate reference tile, never a partial shortcut.
                bool residentEligible=diagnosticGinResident&&diagnosticGinSource==8&&curvedAmpActive&&(upgraded||filterHold>0||filterContour);
                for(int j=0;j<n&&residentEligible;++j)
                    residentEligible=!std::get<47>(*frames[size_t(j)])&&std::get<16>(*frames[size_t(j)])>0.f;
                if(residentEligible){
                    GinResidentWorkspace workspace;
                    ginResidentBegin(workspace,base);
                    for(int j=0;j<n&&eventFree;++j)
                        eventFree=ginResidentGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB,workspace,voiceWork.count==24&&released==16);
                    ginResidentFinish(workspace,base);
                }else if(diagnosticGinResident&&diagnosticGinSource==8){
                    diagnosticGinCounts[20]+=uint64_t(n);
                    for(int j=0;j<n&&eventFree;++j)
                        eventFree=ginTileGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB);
                }else if(diagnosticGinSource>=9){
                    std::array<GinAgeGroup,ginTileCapacity> ageNotes;''')
    return '#include "GinResidentBridge0928.h"\n'+s

def patch_tree(root):
    p=root/'Source/PluginProcessor.cpp';p.write_text(transform(p.read_text()))
    p=root/'Source/PluginProcessor.h';s=p.read_text()
    s=once(s,'std::array<uint64_t,19> ginSourceCountsForTesting','std::array<uint64_t,23> ginSourceCountsForTesting')
    s=once(s,'std::array<uint64_t,19> diagnosticGinCounts','bool diagnosticGinResident=false;\n    std::array<uint64_t,23> diagnosticGinCounts')
    s=once(s,'    void useGinSourceForTesting(int mode)','    void useGinResidentForTesting(bool enabled) noexcept {diagnosticGinResident=enabled;}\n    void useGinSourceForTesting(int mode)')
    p.write_text(s)
    p=root/'Tests/PadStackQuick0928.h';s=p.read_text()
    # Match the long-form prior 6.4s test contract, not its rejected DSP.
    s=once(s,'mode!=63&&mode!=71&&mode!=79&&mode!=87','mode!=71&&mode!=119')
    s=once(s,'p->useGinSourceForTesting(mode==63?7:mode==71?8:mode==79?9:10);','p->useGinSourceForTesting(8);\n        p->useGinResidentForTesting(mode==119);')
    s=once(s,'gin_profile_group_ages\\n','gin_profile_group_ages,gin_resident_groups,gin_resident_context_fallback,gin_resident_invalid,gin_resident_full_groups,render_factor,final_active,final_released\\n')
    s=once(s,'const int frames=int(3.2*c.rate)','const int frames=int(6.4*c.rate)')
    s=once(s,'struct Row{int frame,midi,active,released;double ms;};','struct Row{int frame,midi,active,released;double ms;int latency;};')
    s=once(s,'trace.push_back({i,events,counts[0],counts[1],ms});','trace.push_back({i,events,counts[0],counts[1],ms,p->getLatencySamples()});')
    s=once(s,'index,midi_events,active,released,milliseconds,deadline_ms\\n','index,midi_events,active,released,milliseconds,deadline_ms,latency_samples\\n')
    s=once(s,"<<r.ms<<','<<deadline<<'\\n';","<<r.ms<<','<<deadline<<','<<r.latency<<'\\n';")
    s=once(s,"for(auto x:gin)sum<<','<<x;sum<<'\\n';sum.flush();","for(auto x:gin)sum<<','<<x;sum<<','<<4<<','<<trace.back().active<<','<<trace.back().released<<'\\n';sum.flush();")
    p.write_text(s)
    p=root/'CMakeLists.txt';s=p.read_text()
    a='Source/GinActualTailCohort0928.cpp Source/PositiveSaw.cpp'
    assert s.count(a)==3
    s=s.replace(a,'Source/GinActualTailCohort0928.cpp Source/GinResidentBridge0928.cpp Source/GinPackedCutoff0928.cpp Source/PositiveSaw.cpp')
    s+='''
add_executable(SpaceInfinityGinResident0928 Tests/GinResidentTest0928.cpp Source/GinPackedCutoff0928.cpp Source/GinResidentBridge0928.cpp)
target_include_directories(SpaceInfinityGinResident0928 PRIVATE Source)
set_property(TARGET SpaceInfinityGinResident0928 PROPERTY CXX_STANDARD 17)
if(MSVC)
  set_source_files_properties(Source/GinResidentBridge0928.cpp Source/GinPackedCutoff0928.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/fp:strict")
  target_compile_options(SpaceInfinityGinResident0928 PRIVATE /arch:AVX2 /fp:strict /UNDEBUG)
else()
  set_source_files_properties(Source/GinResidentBridge0928.cpp Source/GinPackedCutoff0928.cpp PROPERTIES COMPILE_OPTIONS "-mavx2;-ffp-contract=off;-fno-fast-math")
  target_compile_options(SpaceInfinityGinResident0928 PRIVATE -mavx2 -ffp-contract=off -fno-fast-math -UNDEBUG)
endif()
'''
    p.write_text(s)

if __name__=='__main__':
    patch_tree(Path(sys.argv[1]) if len(sys.argv)>1 else Path('native-vst3'))
    print('Applied guarded resident original lifetime/control processor group, 4x diagnostic mode only')
