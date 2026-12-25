"""CI-only exact MIDI-segment LFO cohort dataflow. No production edits."""
from pathlib import Path
h=Path("native-vst3/Source/PluginProcessor.h")
c=Path("native-vst3/Source/PluginProcessor.cpp")
t=Path("native-vst3/Tests/RealtimeStress0928.h")
def edit(p,replacements):
 s=p.read_text()
 for a,b in replacements:
  assert s.count(a)==1,(p,a,s.count(a))
  s=s.replace(a,b)
 p.write_text(s)
edit(h,[
("    bool qaAgePacket=false;", "    bool qaLfoCohort=false;\n    std::array<uint64_t,7> qaLfoCohortCounts{}; // visits, shared, calculated, nonadjacent, builds, groups, members\n    bool qaAgePacket=false;"),
("    bool qaAgePacketForTesting() const noexcept", "    bool qaLfoCohortForTesting() const noexcept {return qaLfoCohort;}\n    auto qaLfoCohortCountsForTesting() const noexcept {return qaLfoCohortCounts;}\n    bool qaAgePacketForTesting() const noexcept")])
edit(c,[
('    if(qaAgePacket&&!(qaPitchDependency&&qaDrain&&qaNoiseAge&&ageGainMode==1&&ageOnsetFilterMode==2))std::abort();',
'''    if(qaAgePacket&&!(qaPitchDependency&&qaDrain&&qaNoiseAge&&ageGainMode==1&&ageOnsetFilterMode==2))std::abort();
    qaLfoCohort=std::getenv("INFINITY_QA_LFO_COHORT")!=nullptr;qaLfoCohortCounts={};
    if(qaLfoCohort&&!qaAgePacket)std::abort();'''),
('    bool groupedLocalLfos=false,groupedLocalControls=false;',
'''    bool groupedLocalLfos=false,groupedLocalControls=false;
    // Cohort IDs are fixed for a MIDI segment. Independent LFO state can
    // only diverge if its input or advancement differs; both are identical
    // for equal initial tuples on this render block. No shared note clock.
    constexpr size_t lfoSlots=std::tuple_size<decltype(voices)>::value;
    static_assert(lfoSlots<=32);
    std::array<size_t,lfoSlots> qaLfoGroup{};
    std::array<infinity::LfoFrameMemo,lfoSlots> qaLfoFrame{};'''),
('''        groupedLocalLfos=false;groupedLocalControls=false;
        if(voiceSpecificLfos&&voiceWork.count>=4){''',
'''        groupedLocalLfos=false;groupedLocalControls=false;
        if(qaLfoCohort&&voiceSpecificLfos){
            std::array<size_t,lfoSlots> representatives{};
            size_t nGroups=0,nMembers=0;
            for(size_t k=0;k<voiceWork.count;++k){
                const auto slot=voiceWork.indices[k];const auto& v=voices[slot];
                if(!v.active||v.retireRemaining>0)continue;
                size_t group=0;
                for(;group<nGroups;++group){
                    const auto& other=voices[representatives[group]];
                    if(infinity::LfoFrameMemo::same(v.lfoPhase,v.lfoAge,v.lfoMemory,other.lfoPhase,other.lfoAge,other.lfoMemory))break;
                }
                if(group==nGroups)representatives[nGroups++]=slot;
                qaLfoGroup[slot]=group;++nMembers;
            }
            if(qaDrainCount){++qaLfoCohortCounts[4];qaLfoCohortCounts[5]+=nGroups;qaLfoCohortCounts[6]+=nMembers;}
        }
        if(voiceSpecificLfos&&voiceWork.count>=4){'''),
('        infinity::LfoFrameMemo lfoMemo;',
'''        infinity::LfoFrameMemo lfoMemo;
        uint32_t qaLfoReady=0;
        size_t qaPreviousGroup=lfoSlots;'''),
('''                const bool memo=groupedLocalLfos&&voiceWork.count>=4;
                memoHit=memo&&lfoMemo.restore(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);
                if(!memoHit){
                    if(memo)lfoMemo.begin(v.lfoPhase,v.lfoAge,v.lfoMemory);''',
'''                const bool cohort=qaLfoCohort&&voiceWork.count>=4;
                const size_t group=cohort?qaLfoGroup[voiceSlot]:0;
                const uint32_t groupBit=uint32_t(1)<<group;
                auto& entry=qaLfoFrame[group];
                const bool memo=!cohort&&groupedLocalLfos&&voiceWork.count>=4;
                bool restored=false;
                if(cohort){
                    if(qaDrainCount)++qaLfoCohortCounts[0];
                    if(qaLfoReady&groupBit){
                        if(qaDrainCount){
                            if(!infinity::LfoFrameMemo::same(v.lfoPhase,v.lfoAge,v.lfoMemory,entry.phaseBefore,entry.ageBefore,entry.memoryBefore))std::abort();
                            ++qaLfoCohortCounts[1];
                            if(qaPreviousGroup!=group)++qaLfoCohortCounts[3];
                        }
                        v.lfoPhase=entry.phaseAfter;v.lfoAge=entry.ageAfter;v.lfoMemory=entry.memoryAfter;
                        voiceLfoValues=entry.values;voiceModulation=entry.routes;
                        restored=true;
                        // The separate local control cache is still one entry.
                        // Only an adjacent same cohort permits its reuse.
                        memoHit=qaPreviousGroup==group;
                    }else if(qaDrainCount){++qaLfoCohortCounts[2];entry.begin(v.lfoPhase,v.lfoAge,v.lfoMemory);}
                    qaPreviousGroup=group;
                }else{
                    memoHit=memo&&lfoMemo.restore(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);
                    restored=memoHit;
                    qaPreviousGroup=lfoSlots;
                }
                if(!restored){
                    if(memo)lfoMemo.begin(v.lfoPhase,v.lfoAge,v.lfoMemory);'''),
('''                    if(memo)lfoMemo.end(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);''',
'''                    if(cohort){entry.end(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);qaLfoReady|=groupBit;}
                    else if(memo)lfoMemo.end(v.lfoPhase,v.lfoAge,v.lfoMemory,voiceLfoValues,voiceModulation);''')])
edit(t,[('        std::printf("QA_AGE_PACKET_MODE,','''        std::printf("QA_LFO_COHORT_MODE,%d,%d\\n",scenario,int(p->qaLfoCohortForTesting()));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_LFO_COHORT_COUNTS,%d",scenario);
            for(auto n:p->qaLfoCohortCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(n));
            std::printf("\\n");
        }
        std::printf("QA_AGE_PACKET_MODE,''')])
print("CI-only X segment-indexed deterministic LFO cohort packet applied.")
