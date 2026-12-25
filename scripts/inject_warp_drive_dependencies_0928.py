"""CI only. Extend the exact note field proof to post-filter local target5.
Unknown local pitch route25 deliberately remains fallback."""
from pathlib import Path
import hashlib
root=Path(__file__).resolve().parents[1]
src=root/'native-vst3/Source';test=root/'native-vst3/Tests/RealtimeStress0928.h'
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
h=src/'PluginProcessor.h';s=h.read_text()
s=once(s,'bool qaAmpDependencies=false,qaDemandAmp=false;', 'bool qaAmpDependencies=false,qaDemandAmp=false,qaDriveDependency=false;\n    std::array<uint64_t,2> qaDriveCounts{};')
s=once(s,'qaDemandAmpCounts.fill(0);}', 'qaDemandAmpCounts.fill(0);qaDriveCounts.fill(0);}')
s=once(s,'    bool qaDemandAmpForTesting() const noexcept {return qaDemandAmp;}', '''    bool qaDemandAmpForTesting() const noexcept {return qaDemandAmp;}
    bool qaDriveDependencyForTesting() const noexcept {return qaDriveDependency;}
    auto qaDriveCountsForTesting() const noexcept {return qaDriveCounts;}''')
h.write_text(s)
p=src/'PluginProcessor.cpp';s=p.read_text()
s=once(s,'    qaDemandAmp=std::getenv("INFINITY_QA_DEMAND_AMP")!=nullptr;', '''    qaDemandAmp=std::getenv("INFINITY_QA_DEMAND_AMP")!=nullptr;
    qaDriveDependency=std::getenv("INFINITY_QA_DRIVE_DEPENDENCY")!=nullptr;
    if(qaDriveDependency&&!qaDemandAmp)std::abort();''')
s=once(s,'    bool localAttackDependency=false,localCutoffDependency=false;', '    bool localAttackDependency=false,localCutoffDependency=false,localDriveDependency=false;')
s=once(s,'        else if(fineDependencies&&dst==8)localMixDependency=true;', '''        // Target5 is consumed only by the existing downstream local drive;
        // it is not an input to SharedVoiceControls or PreparedNoteKinetics.
        else if(fineDependencies&&qaDriveDependency&&dst==5)localDriveDependency=true;
        else if(fineDependencies&&dst==8)localMixDependency=true;''')
s=once(s,'    localAttackDependency=localMotionOnly&&localAttackDependency;', '    localAttackDependency=localMotionOnly&&localAttackDependency;\n    localDriveDependency=localMotionOnly&&localDriveDependency;')
s=once(s,'            if(movingModulation[5]!=0.0f){', '''            if(movingModulation[5]!=0.0f){
                if(diagnosticCountLegacyDependencies){
                    ++qaDriveCounts[0];
                    if(localDriveDependency&&shareNoteControls)++qaDriveCounts[1];
                }''')
p.write_text(s)
s=test.read_text()
# Expand all seven shared overlap/automation/coverage comparisons, not the
# case53-only signature switch or the original non-targeted suite.
a='||scenario==53'
assert s.count(a)==6,s.count(a)
s=s.replace(a,a+'||scenario==54||scenario==55')
s=once(s,'if(scenario==52){set("modRoute7_2",5);set("modDepth7_2",.08f);}', '''if(scenario==52||scenario==54){set("modRoute7_2",5);set("modDepth7_2",.08f);}
                        // 54 retains drive but introduces an unsupported local
                        // pitch target25. Keep fail-closed note-field fallback.
                        if(scenario==54){set("modRoute6_1",25);set("modDepth6_1",.02f);}
                        // 55 uses a real third-LFO local drive rather than
                        // amplitude envelope drive, with noise route removed.
                        if(scenario==55){set("modRoute6_1",5);set("modDepth6_1",.08f);}''')
s=once(s,'        std::printf("QA_AGG_DIRECT_DEMAND,%d,%d,%d\\n",scenario,int(p->qaDirectForTesting()),int(p->qaDemandAmpForTesting()));','''        std::printf("QA_AGG_DIRECT_DEMAND,%d,%d,%d\\n",scenario,int(p->qaDirectForTesting()),int(p->qaDemandAmpForTesting()));
        std::printf("QA_DRIVE_DEPENDENCY,%d,%d\\n",scenario,int(p->qaDriveDependencyForTesting()));''')
s=once(s,'            for(auto value:p->qaDemandAmpCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));','''            for(auto value:p->qaDemandAmpCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\nQA_DRIVE_LOCAL_COUNTS,%d",scenario);
            for(auto value:p->qaDriveCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));''')
s=once(s,'    if(rateArchitecture&&std::getenv("INFINITY_CLEAN_WARP_SUITE")){','''    if(rateArchitecture&&rateMultiplier==1&&std::getenv("INFINITY_QA_DRIVE_SUITE")){
        for(int scenario:{46,44,51,52,53,54,55})
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,scenario,0,.75f,true);
        return 0;
    }
    if(rateArchitecture&&std::getenv("INFINITY_CLEAN_WARP_SUITE")){''')
test.write_text(s)
print("Verified local post-filter drive proof and unsupported pitch control fixture anchors.")
