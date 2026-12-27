"""Research-only age-major packed cutoff on the existing bounded full-rate tile.
Apply after prefix injection. No production/default/state or other source change.
"""
from pathlib import Path
import sys

def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a[:100])
    return s.replace(a,b,1)

def transform(s):
    start=s.index('    const auto ginTilePrepare=')
    end=s.index('    const auto ginPrefixGroup=',start)
    existing=s[start:end]
    bindstart=existing.index('        const auto& scalar=')
    bindend=existing.index('        auto& voiceModulation=',bindstart)
    bindings=existing[bindstart:bindend]
    early_start=existing.index('        auto& voiceModulation=')
    cutoff_start=existing.index('            float targetVoiceFc=commonCutoff;')
    cutoff_end=existing.index('            const float voiceFc=v.smoothFc;',cutoff_start)
    early=existing[early_start:cutoff_start]
    cutoff=existing[cutoff_start:cutoff_end]
    suffix=existing[cutoff_end:]
    level_start=early.index('            const auto levelForVoice=')
    level_end=early.index('\n',level_start)
    level=early[level_start:level_end]
    # Store the age-local dependencies only. Memo-owned controls and modulation
    # are copied because the next lane may mutate them. No audio/phase state
    # crosses generations or MIDI boundaries; all suffixes complete this age.
    pieces='''    struct GinPackedLocal {
        std::array<float,28> moving;
        std::array<float,3> lfo;
        infinity::SharedVoiceControls controls;
        bool shareNoteControls,localAttackNeeded,voiceHasSub,usePreparedKinetics;
        float voiceSubLevel,voiceAttack,voiceRelease,voiceAttackStep,voiceSustain,voiceDecayStep,timing,voiceSignature,filterEnv;
    };
    const auto ginPackedEarly=[&](const GinTileFrame& context,size_t voiceSlot,
                                  GinAgeControlMemo& memo,GinPackedLocal& saved,
                                  infinity::gin0928::cutoff::Lane& lane){
'''+bindings+early+'''        saved={movingModulation,voiceLfoValues,noteControls,shareNoteControls,localAttackNeeded,voiceHasSub,usePreparedKinetics,
            voiceSubLevel,voiceAttack,voiceRelease,voiceAttackStep,voiceSustain,voiceDecayStep,timing,voiceSignature,filterEnv};
        lane={v.lifePhase,v.calibration.cutoff,movingModulation[1],filterEnv,v.velocity,
              filterKeyTrack>0?infinity::filterKeyOctaves(v.pitch,filterKeyTrack):0.f,v.smoothFc};
    };
    const auto ginPackedLate=[&](const GinTileFrame& context,size_t voiceSlot,
                                  std::array<GinTileResult,24>& results,GinAgeNote& prepared,
                                  const GinPackedLocal& saved,const infinity::gin0928::cutoff::Result* packed){
'''+bindings+'''        auto& v=voices[voiceSlot];
        const auto& movingModulation=saved.moving;
        const auto& voiceLfoValues=saved.lfo;
        const auto& noteControls=saved.controls;
        const bool shareNoteControls=saved.shareNoteControls,localAttackNeeded=saved.localAttackNeeded,
                   voiceHasSub=saved.voiceHasSub,usePreparedKinetics=saved.usePreparedKinetics;
        const float voiceSubLevel=saved.voiceSubLevel,voiceAttack=saved.voiceAttack,voiceRelease=saved.voiceRelease,
                    voiceAttackStep=saved.voiceAttackStep,voiceSustain=saved.voiceSustain,voiceDecayStep=saved.voiceDecayStep,
                    timing=saved.timing,voiceSignature=saved.voiceSignature,filterEnv=saved.filterEnv;
        const auto& kinetics=preparedNoteKinetics[voiceSlot];
        const auto& voiceAmpCurves=voiceSignature>0?signatureAmpCurves:originalAmpCurves;
        const bool boundedGinMath=true; // Only used inside the already bounded mode 8 tile.
'''+level+'''
        if(packed){
            // No approximate value is ever entered in the exact cutoff cache.
            v.smoothFc=packed->smooth;
        }else{
'''+cutoff+'''        }
'''+suffix
    s=s[:end]+pieces+s[end:]
    # Keep shared cutoff, invalid context, and non-bounded modes on the
    # original full group. A nonfinite lane after the early phase uses the
    # original scalar cutoff continuation, not a repeated control update.
    insert=s.index('    constexpr int ginTileCapacity=',end)
    wrapper='''    const auto ginPackedGroup=[&](const GinTileFrame& context,size_t base,std::array<GinTileResult,24>& results,
                                  infinity::gin0928::TilePhase& phaseA,infinity::gin0928::TilePhase& phaseB,bool full){
'''+bindings+'''        const infinity::gin0928::cutoff::Inputs inputs{
            fc,float(sr*.4),declick?cutoffSmoothing:1.f,soundLife,filterAmount,filterVelocity,
            modernExpression?1.f:.5f,character,detail[2],filterSpreadScale,filterKeyTrack,upgraded};
        const auto finite=[](auto x){return std::isfinite(x);};
        if(shareCutoff||!finite(inputs.fc)||!finite(inputs.upper)||inputs.upper<20.f||
           !finite(inputs.smoothing)||!finite(inputs.soundLife)||!finite(inputs.filterAmount)||
           !finite(inputs.filterVelocity)||!finite(inputs.character)||!finite(inputs.spread)||
           !finite(inputs.spreadScale)||!finite(inputs.keyTrack)){
            ++diagnosticGinCounts[20];
            return ginTileGroup(context,base,results,phaseA,phaseB);
        }
        const bool profilePrefix=diagnosticCountPadTables&&(diagnosticGinCounts[8]%16==0);
        const auto stamp=profilePrefix?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
        GinAgeControlMemo memo;
        GinPackedLocal locals[8];
        infinity::gin0928::cutoff::Lane lanes[8];
        infinity::gin0928::cutoff::Result packed[8];
        bool valid=true;
        for(size_t n=0;n<8;++n){
            auto& x=lanes[n];
            ginPackedEarly(context,base+n,memo,locals[n],x);
            valid=valid&&finite(x.lifePhase)&&finite(x.calibration)&&finite(x.motion)&&finite(x.filterEnvelope)&&
                finite(x.velocity)&&finite(x.keyOctaves)&&finite(x.smooth);
        }
        if(valid){
            infinity::gin0928::cutoff::eight(inputs,lanes,packed);
            for(size_t n=0;n<8;++n)valid=valid&&finite(packed[n].octave)&&finite(packed[n].target)&&finite(packed[n].smooth);
        }
        if(valid){++diagnosticGinCounts[19];if(full)++diagnosticGinCounts[22];}
        else ++diagnosticGinCounts[21];
        GinAgeGroup ageNotes;
        for(size_t n=0;n<8;++n)
            if(!ginPackedLate(context,base+n,results,ageNotes[n],locals[n],valid?&packed[n]:nullptr))return false;
        if(profilePrefix)diagnosticGinCounts[13]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-stamp).count());
        return ginPrefixGroup(context,base,results,phaseA,phaseB,&ageNotes);
    };
'''
    s=s[:insert]+wrapper+s[insert:]
    s=once(s,'''                if(diagnosticGinSource>=9){
                    std::array<GinAgeGroup,ginTileCapacity> ageNotes;''','''                if(diagnosticGinPackedCutoff&&diagnosticGinSource==8){
                    for(int j=0;j<n&&eventFree;++j)
                        eventFree=ginPackedGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB,voiceWork.count==24&&released==16);
                }else if(diagnosticGinSource>=9){
                    std::array<GinAgeGroup,ginTileCapacity> ageNotes;''')
    return '#include "GinPackedCutoff0928.h"\n'+s

def patch_tree(root):
    p=root/'Source/PluginProcessor.cpp';p.write_text(transform(p.read_text()))
    p=root/'Source/PluginProcessor.h';s=p.read_text()
    s=once(s,'std::array<uint64_t,19> ginSourceCountsForTesting','std::array<uint64_t,23> ginSourceCountsForTesting')
    s=once(s,'std::array<uint64_t,19> diagnosticGinCounts','bool diagnosticGinPackedCutoff=false;\n    std::array<uint64_t,23> diagnosticGinCounts')
    s=once(s,'    void useGinSourceForTesting(int mode)', '    void useGinPackedCutoffForTesting(bool enabled) noexcept {diagnosticGinPackedCutoff=enabled;}\n    void useGinSourceForTesting(int mode)')
    p.write_text(s)
    p=root/'Tests/PadStackQuick0928.h';s=p.read_text()
    s=once(s,'mode!=63&&mode!=71&&mode!=79&&mode!=87','mode!=71&&mode!=111')
    s=once(s,'p->useGinSourceForTesting(mode==63?7:mode==71?8:mode==79?9:10);',
        'p->useGinSourceForTesting(8);\n        p->useGinPackedCutoffForTesting(mode==111);')
    s=once(s,'gin_profile_group_ages\\n','gin_profile_group_ages,gin_packed_cutoff_groups,gin_packed_shared_or_context,gin_packed_invalid_lanes,gin_packed_full_groups\\n')
    s=once(s,'const int frames=int(3.2*c.rate)','const int frames=int(6.4*c.rate)')
    s=once(s,'struct Row{int frame,midi,active,released;double ms;};','struct Row{int frame,midi,active,released;double ms;int latency;};')
    s=once(s,'trace.push_back({i,events,counts[0],counts[1],ms});',
        'trace.push_back({i,events,counts[0],counts[1],ms,p->getLatencySamples()});')
    s=once(s,'index,midi_events,active,released,milliseconds,deadline_ms\\n',
        'index,midi_events,active,released,milliseconds,deadline_ms,latency_samples\\n')
    s=once(s,"<<r.ms<<','<<deadline<<'\\n';","<<r.ms<<','<<deadline<<','<<r.latency<<'\\n';")
    s=once(s,'gin_packed_full_groups\\n','gin_packed_full_groups,render_factor,final_active,final_released\\n')
    s=once(s,"for(auto x:gin)sum<<','<<x;sum<<'\\n';sum.flush();",
        "for(auto x:gin)sum<<','<<x;sum<<','<<4<<','<<trace.back().active<<','<<trace.back().released<<'\\n';sum.flush();")
    p.write_text(s)
    p=root/'CMakeLists.txt';s=p.read_text()
    a='Source/GinActualTailCohort0928.cpp Source/PositiveSaw.cpp'
    assert s.count(a)==3
    # Match the existing target and source lists. Override per-file strict
    # options only for this new TU, never enable AVX2 on the processor TU.
    s=s.replace(a,'Source/GinActualTailCohort0928.cpp Source/GinPackedCutoff0928.cpp Source/PositiveSaw.cpp')
    s+='''
add_executable(SpaceInfinityGinPackedCutoff0928 Tests/GinPackedCutoffTest0928.cpp Source/GinPackedCutoff0928.cpp)
target_include_directories(SpaceInfinityGinPackedCutoff0928 PRIVATE Source)
set_property(TARGET SpaceInfinityGinPackedCutoff0928 PROPERTY CXX_STANDARD 17)
if(MSVC)
  set_source_files_properties(Source/GinPackedCutoff0928.cpp PROPERTIES COMPILE_OPTIONS "/arch:AVX2;/fp:strict")
  target_compile_options(SpaceInfinityGinPackedCutoff0928 PRIVATE /fp:strict /UNDEBUG)
else()
  set_source_files_properties(Source/GinPackedCutoff0928.cpp PROPERTIES COMPILE_OPTIONS "-mavx2;-ffp-contract=off;-fno-fast-math")
  target_compile_options(SpaceInfinityGinPackedCutoff0928 PRIVATE -ffp-contract=off -fno-fast-math -UNDEBUG)
endif()
'''
    p.write_text(s)
if __name__=='__main__':
    patch_tree(Path(sys.argv[1]) if len(sys.argv)>1 else Path('native-vst3'))
    print('Applied actual guarded 4x age-major packed cutoff with original chronological continuation')
