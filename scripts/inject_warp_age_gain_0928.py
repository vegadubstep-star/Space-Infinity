"""Isolated QA-only age-synchronization of VCA and postfilter drive."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/"native-vst3"
def patch(file,pairs):
    p=root/file;s=p.read_text()
    for a,b in pairs:
        assert s.count(a)==1,(file,a,s.count(a))
        s=s.replace(a,b,1)
    p.write_text(s)
(root/"Source/AgeGainProbe.h").write_text(r'''#pragma once
#include <array>
#include <cstdint>
#include <cstdlib>
namespace warpstudy {
struct AgeGainProbe {
    static constexpr unsigned delay=32;
    struct Packet {float gain=0,drive=0;};
    struct Slot {
        std::array<Packet,delay> ring{};
        uint64_t age=0,last=0;
        unsigned n=0;
        bool live=false;
    };
    std::array<Slot,24> slots{};
    unsigned mode=0;
    bool count=false;
    std::array<uint64_t,5> counts{}; // visits, starts, startup, valid, nonzero delayed drive
    void prepare(unsigned m,bool c) noexcept {slots={};mode=m;count=c;counts={};}
    Packet tick(unsigned slot,uint64_t age,uint64_t frame,Packet input) noexcept {
        if(slot>=slots.size())std::abort();
        auto& s=slots[slot];
        if(!s.live||s.age!=age){s.age=age;s.n=0;s.live=true;if(count)++counts[1];}
        else if(s.last+1!=frame)std::abort();
        s.last=frame;
        const auto i=s.n&(delay-1);
        const bool valid=s.n>=delay;
        const Packet result=valid?s.ring[i]:Packet{};
        s.ring[i]=input;++s.n;
        if(count){++counts[0];++counts[valid?3:2];if(result.drive!=0)++counts[4];}
        return result;
    }
};
}
''')
patch("Source/PluginProcessor.h",[
    ('#include "AggregateBank.h"','#include "AggregateBank.h"\n#include "AgeGainProbe.h"'),
    ('    warpstudy::AggregateBank qaAggregate;','    warpstudy::AggregateBank qaAggregate;\n    warpstudy::AgeGainProbe qaAgeGain;'),
    ('    bool qaDriveDependencyForTesting() const noexcept {return qaDriveDependency;}','    bool qaDriveDependencyForTesting() const noexcept {return qaDriveDependency;}\n    unsigned qaAgeGainModeForTesting() const noexcept {return qaAgeGain.mode;}\n    auto qaAgeGainCountsForTesting() const noexcept {return qaAgeGain.counts;}')])
patch("Source/PluginProcessor.cpp",[
    ('    if(qaDriveDependency&&!qaDemandAmp)std::abort();','''    const unsigned ageGainMode=std::getenv("INFINITY_QA_AGE_DRIVE")?2u:(std::getenv("INFINITY_QA_AGE_GAIN")?1u:0u);
    if(ageGainMode&&!(qaAggregate.enabled&&qaAggregate.candidate&&qaAggregate.direct&&qaDemandAmp&&qaDriveDependency))std::abort();
    qaAgeGain.prepare(ageGainMode,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);
    if(qaDriveDependency&&!qaDemandAmp)std::abort();'''),
    ('            if(movingModulation[5]!=0.0f){\n                if(diagnosticCountLegacyDependencies){','''            const float currentLevel=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);
            float level=currentLevel,processedDrive=movingModulation[5];
            if(qaAgeGain.mode){
                const auto delayed=qaAgeGain.tick(unsigned(voiceSlot),uint64_t(v.age),qaAggregate.frame,{currentLevel,processedDrive});
                level=delayed.gain;
                if(qaAgeGain.mode==2)processedDrive=delayed.drive;
            }
            if(movingModulation[5]!=0.0f&&diagnosticCountLegacyDependencies){'''),
    ('                    if(localDriveDependency&&shareNoteControls)++qaDriveCounts[1];\n                }\n                const float ratio=(1.0f+9.0f*juce::jlimit(0.0f,1.0f,drive+.45f*movingModulation[5]))/(1.0f+9.0f*drive);','''                    if(localDriveDependency&&shareNoteControls)++qaDriveCounts[1];
            }
            if(processedDrive!=0.0f){
                const float ratio=(1.0f+9.0f*juce::jlimit(0.0f,1.0f,drive+.45f*processedDrive))/(1.0f+9.0f*drive);'''),
    ('            const float level=(1-ampVelocity+ampVelocity*v.velocity)*v.env*0.14f*labLevel*((upgraded?1+v.calibration.gain*character*.025f:1)+v.calibration.gain*detail[4]*voiceLevelScale);\n','')])
patch("Tests/RealtimeStress0928.h",[
    ('        std::printf("QA_DRIVE_DEPENDENCY,%d,%d\\n",scenario,int(p->qaDriveDependencyForTesting()));','''        std::printf("QA_DRIVE_DEPENDENCY,%d,%d\\n",scenario,int(p->qaDriveDependencyForTesting()));
        std::printf("QA_AGE_GAIN_MODE,%d,%u\\n",scenario,p->qaAgeGainModeForTesting());
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_AGE_GAIN_COUNTS,%d",scenario);
            for(auto value:p->qaAgeGainCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\n");
        }''')])
print("Age-gain and postfilter drive QA patch anchors verified.")
