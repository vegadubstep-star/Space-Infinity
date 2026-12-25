"""Explicit CI-only extension of E's independent envelope field proof.
No source delay, quality, voice count, or oscillator changes in either arm."""
from pathlib import Path
import shutil
root=Path(__file__).resolve().parents[1]
src=root/'native-vst3/Source'
test=root/'native-vst3/Tests/RealtimeStress0928.h'
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
shutil.copyfile(root/'scripts/research-amp-dependency-0928/LocalAmpTimes.h',src/'LocalAmpTimes.h')
h=src/'PluginProcessor.h';s=h.read_text()
s=once(s,'    std::array<uint64_t,5> qaFineLocalCounts{};','''    std::array<uint64_t,5> qaFineLocalCounts{};
    bool qaAmpDependencies=false;
    std::array<uint64_t,6> qaAmpLocalCounts{};''')
s=once(s,'qaFineLocalCounts.fill(0);}','qaFineLocalCounts.fill(0);qaAmpLocalCounts.fill(0);}')
s=once(s,'    void qaAggregateReportForTesting','''    auto qaAmpLocalCountsForTesting() const noexcept {return qaAmpLocalCounts;}
    bool qaAmpDependenciesForTesting() const noexcept {return qaAmpDependencies;}
    void qaAggregateReportForTesting''')
h.write_text(s)
p=src/'PluginProcessor.cpp';s=p.read_text()
s=once(s,'#include "PreparedNoteKinetics.h"','#include "PreparedNoteKinetics.h"\n#include "LocalAmpTimes.h"')
s=once(s,'    qaFineDependencies=std::getenv("INFINITY_QA_FINE_DEPENDENCIES")!=nullptr;','''    qaFineDependencies=std::getenv("INFINITY_QA_FINE_DEPENDENCIES")!=nullptr;
    qaAmpDependencies=std::getenv("INFINITY_QA_AMP_DEPENDENCIES")!=nullptr;''')
s=once(s,'    bool localMixDependency=false,localResDependency=false,localNoiseDependency=false;', '''    bool localMixDependency=false,localResDependency=false,localNoiseDependency=false;
    bool localSustainDependency=false,localDecayDependency=false,localReleaseDependency=false;''')
s=once(s,'        else if(fineDependencies&&dst==11)localNoiseDependency=true;','''        else if(fineDependencies&&dst==11)localNoiseDependency=true;
        else if(fineDependencies&&qaAggregate.enabled&&qaAmpDependencies&&dst==16)localSustainDependency=true;
        else if(fineDependencies&&qaAggregate.enabled&&qaAmpDependencies&&dst==15)localDecayDependency=true;
        else if(fineDependencies&&qaAggregate.enabled&&qaAmpDependencies&&dst==9)localReleaseDependency=true;''')
s=once(s,'    localNoiseDependency=localMotionOnly&&localNoiseDependency;','''    localNoiseDependency=localMotionOnly&&localNoiseDependency;
    localSustainDependency=localMotionOnly&&localSustainDependency;
    localDecayDependency=localMotionOnly&&localDecayDependency;
    localReleaseDependency=localMotionOnly&&localReleaseDependency;''')
s=once(s,'            const float modulatedRelease=!shareNoteControls?', '''            const bool calculateRelease=!shareNoteControls||localReleaseDependency;
            const float modulatedRelease=calculateRelease?''')
s=once(s,'const float voiceRelease=!shareNoteControls?','const float voiceRelease=calculateRelease?')
s=once(s,'const float voiceSustain=!shareNoteControls?','const float voiceSustain=(!shareNoteControls||localSustainDependency)?')
s=once(s,'const float voiceDecayStep=!shareNoteControls?','const float voiceDecayStep=(!shareNoteControls||localDecayDependency)?')
s=once(s,'            const auto noteBit=uint32_t(1)<<voiceSlot;', '''            if(diagnosticCountLegacyDependencies&&qaAmpDependencies&&shareControls){
                if(localSustainDependency&&voiceSustain!=noteControls.sustain)++qaAmpLocalCounts[0];
                if(localDecayDependency&&voiceDecayStep!=noteControls.decayStep)++qaAmpLocalCounts[1];
                if(localReleaseDependency&&voiceRelease!=noteControls.release(declick,voiceHasSub))++qaAmpLocalCounts[2];
            }
            const auto noteBit=uint32_t(1)<<voiceSlot;''')
s=once(s,'                v.env=v.musicalTail.next(v.env,usePreparedKinetics?kinetics.tailRelease[size_t(voiceHasSub)]', '''                if(diagnosticCountLegacyDependencies&&usePreparedKinetics&&localReleaseDependency)++qaAmpLocalCounts[5];
                v.env=v.musicalTail.next(v.env,usePreparedKinetics&&!localReleaseDependency?kinetics.tailRelease[size_t(voiceHasSub)]''')
s=once(s,'''                v.env=usePreparedKinetics?v.curvedAmp.nextPrepared(v.released,sr,voiceSustain,voiceAmpCurves[0],voiceAmpCurves[1],voiceAmpCurves[2],
                    localAttackNeeded?kinetics.ampWithAttack(voiceHasSub,voiceAttack,ampScale,sr):kinetics.amp[size_t(voiceHasSub)]):''','''                const bool localDecayNeeded=localDecayDependency&&!v.released&&v.curvedAmp.stage==1;
                const bool localReleaseNeeded=localReleaseDependency&&(v.released||v.curvedAmp.stage==3);
                if(diagnosticCountLegacyDependencies&&usePreparedKinetics){
                    if(localDecayNeeded)++qaAmpLocalCounts[3];
                    if(localReleaseNeeded)++qaAmpLocalCounts[4];
                }
                v.env=usePreparedKinetics?v.curvedAmp.nextPrepared(v.released,sr,voiceSustain,voiceAmpCurves[0],voiceAmpCurves[1],voiceAmpCurves[2],
                    (localAttackNeeded||localDecayNeeded||localReleaseNeeded)?
                        infinity::withLocalAmpTimes(kinetics,voiceHasSub,voiceAttack,voiceDecayStep,voiceRelease,ampScale,sr,
                            localAttackNeeded,localDecayNeeded,localReleaseNeeded):kinetics.amp[size_t(voiceHasSub)]):''')
p.write_text(s)
s=test.read_text()
# Every existing case untouched. Four additional diagnostic fixtures only.
s=s.replace('||scenario==49','||scenario==49||scenario==50||scenario==51||scenario==52||scenario==53')
s=once(s,'// Sustain is deliberately not supported by this proof.\n                        if(scenario==49){set("modRoute6_2",16);set("modDepth6_2",.13f);}', '''// 49 is the original saturated sustain fixture. 50--53 prove real unsaturated values.
                        if(scenario>=49){set("modRoute6_2",16);set("modDepth6_2",.13f);}
                        if(scenario>=50){
                            // Pad range scales attack by 12: .025s means .300s, longer than this
                            // .125s held interval. Qualify a real curved decay with .012s attack.
                            set("attack",.001f);set("ampSustain",.54f);set("ampDecay",.07f);set("ampHold",.003f);
                            set("ampAttackCurve",.1f);set("ampDecayCurve",-.2f);
                        }
                        if(scenario>=51){
                            set("modRoute7_0",15);set("modDepth7_0",.23f);
                            set("modRoute7_1",9);set("modDepth7_1",.16f);
                        }
                        // Unsupported local post-filter drive route must retain all original fallback semantics.
                        if(scenario==52){set("modRoute7_2",5);set("modDepth7_2",.08f);}
                        // Disarm signature musical-tail routing only in this separate fixture.
                        // Declick remains on, pad scale and long release remain unchanged.
                        if(scenario==53)set("signatureVoicing",0);''')
s=once(s,'        p->qaAggregateReportForTesting(scenario);','''        p->qaAggregateReportForTesting(scenario);
        std::printf("QA_AMP_DEPENDENCIES,%d,%d\\n",scenario,int(p->qaAmpDependenciesForTesting()));''')
s=once(s,'            for(auto value:p->qaFineLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));','''            for(auto value:p->qaFineLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\nQA_AMP_LOCAL_COUNTS,%d",scenario);
            for(auto value:p->qaAmpLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));''')
s=once(s,'        return 0;\n    }\n\n    // Rate-only test:', '''        if(rateMultiplier==1&&std::getenv("INFINITY_QA_AMP_SUITE"))for(int scenario:{50,51,52,53})
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,scenario,0,.75f,true);
        return 0;
    }

    // Rate-only test:''')
test.write_text(s)
print("Exact E field isolation and active sustain/decay/release fixtures injected.")
