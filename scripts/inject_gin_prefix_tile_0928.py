"""Scoped exact note-control prefix scheduling candidate; apply AFTER tile injection.
No production routing change. Mode 9/10: prepare each note's chronological
control ages, then render complete eight-note cohorts in age order. Mode 7/8:
unchanged exact/bounded control ordering reference. Original fallback retained.
"""
from pathlib import Path
import sys

def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a[:120]);return s.replace(a,b,1)

def transform(s):
    # The split is wholly within the guarded tile, not the generic frame route.
    # Preserve bounded reference selection even when a candidate uses fallback.
    s=s.replace('diagnosticGinSource==4||diagnosticGinSource==6||diagnosticGinSource==8',
                'diagnosticGinSource==4||diagnosticGinSource==6||diagnosticGinSource==8||diagnosticGinSource==10')
    s=s.replace('diagnosticGinSource==6||diagnosticGinSource==8)',
                'diagnosticGinSource==6||diagnosticGinSource==8||diagnosticGinSource==10)')
    start=s.index('    const auto ginTileGroup=')
    end=s.index('    constexpr int ginTileCapacity=',start)
    block=s[start:end]
    original_block=block
    bindstart=block.index('        const auto& scalar=')
    bindend=block.index('        const infinity::postsoa::Controls ',bindstart)
    bindings=block[bindstart:bindend]
    # No downstream state in the prefix. Age-local memo is essential:
    # note-local control reuse is keyed by the same-age LFO state.
    note_start=block.index('        for(size_t voiceSlot=base;voiceSlot<base+8;++voiceSlot){')
    note_end=block.index('        infinity::gin0928::CohortLane a[8],b[8];',note_start)
    inner=block[note_start:note_end]
    inner=once(inner,'        for(size_t voiceSlot=base;voiceSlot<base+8;++voiceSlot){\n            auto& v=voices[voiceSlot];\n','        auto& v=voices[voiceSlot];\n')
    assert inner.endswith('        }\n')
    inner=inner[:-len('        }\n')]
    inner=once(inner,'                auto& q=ginDeferred[voiceSlot];','                auto& q=prepared.deferred;')
    inner=once(inner,'                results[voiceSlot].cutoff=voiceFc;results[voiceSlot].resonance=voiceRes;',
        '''                results[voiceSlot].cutoff=voiceFc;results[voiceSlot].resonance=voiceRes;
                // Snapshot only downstream reads of state advanced by the prefix.
                prepared.env=v.env;prepared.subEnvelope=v.subEnvelope;
                return true;''')
    structs='''    struct GinAgeControlMemo {
        std::array<float,28> voiceModulation;
        infinity::LfoFrameMemo lfoMemo;
        infinity::SharedVoiceControls localControls;
        bool localControlsValid=false;
    };
    struct GinAgeNote {
        GinDeferred deferred;
        float env=0,subEnvelope=0;
    };
    using GinAgeGroup=std::array<GinAgeNote,8>;
    const auto ginTilePrepare=[&](const GinTileFrame& context,size_t voiceSlot,
                                 std::array<GinTileResult,24>& results,
                                 GinAgeControlMemo& memo,GinAgeNote& prepared){
'''+bindings+'''        auto& voiceModulation=memo.voiceModulation;
        auto& lfoMemo=memo.lfoMemo;
        auto& localControls=memo.localControls;
        auto& localControlsValid=memo.localControlsValid;
'''+inner+'''    };
'''
    # Keep all downstream code and exact arithmetic order. Both arms use the
    # identical kernel; reference prepares at the original age boundary.
    block=block[:note_start]+block[note_end:]
    block=once(block,'const auto ginTileGroup=','const auto ginPrefixGroup=')
    block=once(block,'infinity::gin0928::TilePhase& phaseB){',
               'infinity::gin0928::TilePhase& phaseB,const GinAgeGroup* preparedGroup){')
    block=once(block,'''        std::array<float,28> voiceModulation;
        infinity::LfoFrameMemo lfoMemo;
        infinity::SharedVoiceControls localControls;
        bool localControlsValid=false;
''','')
    # Prepare AB and rest close over preparedGroup, which is assigned before
    # invoking either lambda. No global ginDeferred copied for this group.
    assert block.count('const auto& q=ginDeferred[voiceSlot];auto& v=voices[voiceSlot];')==2
    block=block.replace('const auto& q=ginDeferred[voiceSlot];auto& v=voices[voiceSlot];',
               'const auto& q=(*preparedGroup)[voiceSlot-base].deferred;auto& v=voices[voiceSlot];',1)
    block=once(block,'const auto& q=ginDeferred[voiceSlot];auto& v=voices[voiceSlot];',
               'const auto& prepared=(*preparedGroup)[voiceSlot-base];const auto& q=prepared.deferred;auto& v=voices[voiceSlot];')
    block=once(block,'if(v.subEnvelope>0.f&&(v.source==0||sampleLayer)){','if(prepared.subEnvelope>0.f&&(v.source==0||sampleLayer)){')
    block=once(block,'mainVoltageHeadroom(v.subEnvelope,','mainVoltageHeadroom(prepared.subEnvelope,')
    block=once(block,'const size_t k=base+n;auto& v=voices[k];auto& q=ginDeferred[k];',
               'const size_t k=base+n;auto& v=voices[k];const auto& q=(*preparedGroup)[n].deferred;')
    block=once(block,'const bool bounded=diagnosticGinSource==8;','const bool bounded=diagnosticGinSource==8||diagnosticGinSource==10;')
    block=once(block,'*v.env*0.14f*labLevel','*(*preparedGroup)[n].env*0.14f*labLevel')
    # Sample every 16th tile only in diagnostic count passes. Timing passes
    # never call the clock. Durations are attribution only, not callback CPU.
    def clocks(b,has_prefix):
        clock_code='''        const bool profile=diagnosticCountPadTables&&(diagnosticGinCounts[8]%16==0);
        using GinClock=std::chrono::steady_clock;
        auto stamp=profile?GinClock::now():GinClock::time_point{};
        const auto mark=[&](size_t counter){
            if(profile){const auto now=GinClock::now();diagnosticGinCounts[counter]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now-stamp).count());stamp=now;}
        };
        if(profile)++diagnosticGinCounts[18];
'''
        anchor='        infinity::gin0928::CohortLane a[8],b[8];'
        if has_prefix:
            b=once(b,'        for(size_t voiceSlot=base;voiceSlot<base+8;++voiceSlot){',
                clock_code+'        for(size_t voiceSlot=base;voiceSlot<base+8;++voiceSlot){')
            b=once(b,anchor,'        mark(13);\n'+anchor)
        else:
            b=once(b,anchor,clock_code+anchor)
        anchor='        for(size_t n=0;n<8;++n)prepareGinAB(base+n,a[n],b[n],va,vb);'
        b=once(b,anchor,'        mark(14);\n'+anchor)
        anchor='        for(size_t k=base;k<base+8;++k)padFrameBank.acquire(k,voices[k]);'
        b=once(b,anchor,'        mark(15);\n'+anchor)
        anchor='        if(diagnosticCountPadTables)++diagnosticPadFrameGroups;'
        b=once(b,anchor,anchor+'\n        mark(16);')
        b=once(b,'        return true;\n    };','        mark(17);\n        return true;\n    };')
        return b
    s='#include <chrono>\n'+s[:start]+clocks(original_block,True)+structs+clocks(block,False)+s[end:]
    # Same group order, preserve per-age note ordering for LFO memo and local
    # shared control cache. Shared cutoff-ratio cache is exact: hits may differ
    # but no approximate grouping is introduced. Prefix per-note chronology
    # never crosses a MIDI/retirement boundary.
    old='''                for(int j=0;j<n&&eventFree;++j)
                    eventFree=ginTileGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB);'''
    new='''                if(diagnosticGinSource>=9){
                    std::array<GinAgeGroup,ginTileCapacity> ageNotes;
                    std::array<GinAgeControlMemo,ginTileCapacity> ageMemo;
                    const bool profilePrefix=diagnosticCountPadTables&&(diagnosticGinCounts[8]%16==0);
                    const auto prefixStamp=profilePrefix?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
                    for(size_t lane=0;lane<8&&eventFree;++lane)
                        for(int j=0;j<n&&eventFree;++j)
                            eventFree=ginTilePrepare(*frames[size_t(j)],base+lane,results[size_t(j)],ageMemo[size_t(j)],ageNotes[size_t(j)][lane]);
                    if(profilePrefix)diagnosticGinCounts[13]+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-prefixStamp).count());
                    if(eventFree)diagnosticGinCounts[12]+=uint64_t(n)*8;
                    for(int j=0;j<n&&eventFree;++j)
                        eventFree=ginPrefixGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB,&ageNotes[size_t(j)]);
                }else{
                    for(int j=0;j<n&&eventFree;++j)
                        eventFree=ginTileGroup(*frames[size_t(j)],base,results[size_t(j)],phaseA,phaseB);
                }'''
    return once(s,old,new)

def patch_tree(root):
    p=root/'Source/PluginProcessor.cpp';p.write_text(transform(p.read_text()))
    p=root/'Source/PluginProcessor.h';s=p.read_text()
    s=once(s,'std::array<uint64_t,12> ginSourceCountsForTesting','std::array<uint64_t,19> ginSourceCountsForTesting')
    s=once(s,'std::array<uint64_t,12> diagnosticGinCounts','std::array<uint64_t,19> diagnosticGinCounts')
    p.write_text(s)
    p=root/'Tests/PadStackQuick0928.h';s=p.read_text()
    s=once(s,'mode!=47&&mode!=55&&mode!=63&&mode!=71','mode!=63&&mode!=71&&mode!=79&&mode!=87')
    s=once(s,'mode==47?5:mode==55?6:mode==63?7:8','mode==63?7:mode==71?8:mode==79?9:10')
    s=once(s,'gin_tile_full_ages\\n','gin_tile_full_ages,gin_prefix_note_ages,gin_profile_prefix_ns,gin_profile_source_ns,gin_profile_ab_rest_ns,gin_profile_primary_ns,gin_profile_tail_post_ns,gin_profile_group_ages\\n')
    p.write_text(s)
if __name__=='__main__':
    patch_tree(Path(sys.argv[1]) if len(sys.argv)>1 else Path('native-vst3'))
    print('Applied guarded chronological note-control prefix schedule; exact downstream age order unchanged')
