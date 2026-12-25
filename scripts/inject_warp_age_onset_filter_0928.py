"""Explicit CI-only downstream fade and filter coefficient age experiment."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/"native-vst3"
def patch(file,pairs):
    p=root/file;s=p.read_text()
    for a,b in pairs:
        assert s.count(a)==1,(file,a,s.count(a))
        s=s.replace(a,b,1)
    p.write_text(s)
(root/"Source/AgeOnsetFilterProbe.h").write_text(r'''#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
namespace warpstudy {
struct AgeOnsetFilterProbe {
    static constexpr unsigned delay=32;
    struct Packet {double g=0;float fc=0,onePole=0,res=0,onset=0;};
    struct Slot {
        std::array<Packet,delay> ring{};
        uint64_t age=0,last=0,n=0;
        bool live=false;
    };
    std::array<Slot,24> slots{};
    unsigned mode=0;
    bool count=false;
    std::array<uint64_t,7> counts{}; // visits, starts, startup, valid, changed fc, changed res, changed onset
    void prepare(unsigned m,bool c) noexcept {slots={};mode=m;count=c;counts={};}
    Packet tick(unsigned slot,uint64_t age,uint64_t frame,Packet input) noexcept {
        if(slot>=slots.size())std::abort();
        auto& s=slots[slot];
        if(!s.live||s.age!=age){s.age=age;s.n=0;s.live=true;if(count)++counts[1];}
        else if(s.last+1!=frame)std::abort();
        s.last=frame;
        const auto i=unsigned(s.n)&(delay-1);
        const bool valid=s.n>=delay;
        // Before a source packet exists, retain valid current coefficients
        // (do not feed zero Hz into an existing filter); new-note gain is zero.
        Packet result=valid?s.ring[i]:input;
        if(!valid)result.onset=0;
        s.ring[i]=input;++s.n;
        if(count){
            ++counts[0];++counts[valid?3:2];
            if(valid){if(result.fc!=input.fc)++counts[4];if(result.res!=input.res)++counts[5];if(result.onset!=input.onset)++counts[6];}
        }
        return result;
    }
};
}
''')
patch("Source/PluginProcessor.h",[
    ('#include "AgeGainProbe.h"','#include "AgeGainProbe.h"\n#include "AgeOnsetFilterProbe.h"'),
    ('    warpstudy::AgeGainProbe qaAgeGain;','    warpstudy::AgeGainProbe qaAgeGain;\n    warpstudy::AgeOnsetFilterProbe qaAgeOnsetFilter;'),
    ('    unsigned qaAgeGainModeForTesting() const noexcept {return qaAgeGain.mode;}','''    unsigned qaAgeGainModeForTesting() const noexcept {return qaAgeGain.mode;}
    unsigned qaAgeOnsetFilterModeForTesting() const noexcept {return qaAgeOnsetFilter.mode;}
    auto qaAgeOnsetFilterCountsForTesting() const noexcept {return qaAgeOnsetFilter.counts;}''')])
patch("Source/PluginProcessor.cpp",[
    ('    qaAgeGain.prepare(ageGainMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);','''    qaAgeGain.prepare(ageGainMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);
    const unsigned ageOnsetFilterMode=std::getenv("INFINITY_QA_AGE_FILTER")?2u:(std::getenv("INFINITY_QA_AGE_ONSET")?1u:0u);
    if(ageOnsetFilterMode&&ageGainMode!=1)std::abort();
    qaAgeOnsetFilter.prepare(ageOnsetFilterMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);'''),
    ('            const float voiceFc=v.smoothFc;','            float voiceFc=v.smoothFc;'),
    ('            const double voiceG=v.filterCoefficients.g;','            double voiceG=v.filterCoefficients.g;'),
    ('            const float voiceOnePole=v.filterCoefficients.onePole;','            float voiceOnePole=v.filterCoefficients.onePole;'),
    ('            const float voiceRes=(!shareNoteControls||localResDependency)?','            float voiceRes=(!shareNoteControls||localResDependency)?'),
    ('            float filtered;\n            float filteredSide=0.0f;','''            float delayedOnsetGain=1.f;
            if(qaAgeOnsetFilter.mode){
                // Only the qualified native clean synth upstream fade and
                // onepole/SVF modes are in scope. Do not silently approximate
                // nonlinear ladder/acid/character filter or sample routes.
                if(!nativeCircuitOnset||v.source!=0||filterMode>4)std::abort();
                const float onset=v.declickRemaining>0?infinity::VoiceOnsetFade::gain(v.declickRemaining,v.declickLength):1.f;
                const auto delayed=qaAgeOnsetFilter.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,
                    {voiceG,voiceFc,voiceOnePole,voiceRes,onset});
                delayedOnsetGain=delayed.onset;
                if(qaAgeOnsetFilter.mode==2){voiceG=delayed.g;voiceFc=delayed.fc;voiceOnePole=delayed.onePole;voiceRes=delayed.res;}
            }
            float filtered;
            float filteredSide=0.0f;'''),
    ('            if(nativeCircuitOnset&&v.declickRemaining>0&&v.source==0)\n                infinity::VoiceOnsetFade::beforeCircuit(voiceL,voiceR,v.declickRemaining,v.declickLength,true);','''            if(qaAgeOnsetFilter.mode){voiceL*=delayedOnsetGain;voiceR*=delayedOnsetGain;}
            else if(nativeCircuitOnset&&v.declickRemaining>0&&v.source==0)
                infinity::VoiceOnsetFade::beforeCircuit(voiceL,voiceR,v.declickRemaining,v.declickLength,true);''')])
p=root/"Tests/RealtimeStress0928.h";s=p.read_text()
assert s.count("scenario==57")==9
# 58 is a separate copy of the new moving lifecycle fixture with filter motion.
s=s.replace("scenario==57","(scenario==57||scenario==58)")
assert s.count("for(int scenario:{46,44,51,52,53,54,55,56,57})")==1
s=s.replace("for(int scenario:{46,44,51,52,53,54,55,56,57})","for(int scenario:{46,44,51,52,53,54,55,56,57,58})")
a='        // Ordinary diagnostic/release runs remain 4x.'
assert s.count(a)==1
s=s.replace(a,'''        if(scenario==58){
            set("filterMode",4);set("stereoFilterUpgrade",1);set("cutoff",3500);
            set("filterEnvAmount",1.5f);set("filterAttack",.008f);set("filterDecay",.09f);set("filterSustain",.35f);set("filterRelease",.1f);
            set("modRoute7_2",1);set("modDepth7_2",.18f);
        }
'''+a)
p.write_text(s)
patch("Tests/RealtimeStress0928.h",[
    ('        std::printf("QA_AGE_GAIN_MODE,%d,%u\\n",scenario,p->qaAgeGainModeForTesting());','''        std::printf("QA_AGE_GAIN_MODE,%d,%u\\n",scenario,p->qaAgeGainModeForTesting());
        std::printf("QA_AGE_ONSET_FILTER_MODE,%d,%u\\n",scenario,p->qaAgeOnsetFilterModeForTesting());
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_AGE_ONSET_FILTER_COUNTS,%d",scenario);
            for(auto value:p->qaAgeOnsetFilterCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\n");
        }''')])
print("Age onset/filter anchors and tenth independent fixture verified.")
