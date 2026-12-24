"""Only after clean-warp and continuity research injections. No production changes."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/"native-vst3/Source/PluginProcessor.cpp"
hdr=root/"native-vst3/Source/PluginProcessor.h"
test=root/"native-vst3/Tests/RealtimeStress0928.h"
def once(s,a,b):
 assert s.count(a)==1,(s.count(a),a)
 return s.replace(a,b,1)
s=hdr.read_text()
s=once(s,'    bool qaWarpControlEnabled=false;','''    bool qaWarpControlEnabled=false,qaFineDependencies=false;
    std::array<uint64_t,5> qaFineLocalCounts{};''')
s=once(s,'void resetLegacyDependenciesCountsForTesting() noexcept {diagnosticLegacyDependenciesCalls.fill(0);}','''void resetLegacyDependenciesCountsForTesting() noexcept {diagnosticLegacyDependenciesCalls.fill(0);qaFineLocalCounts.fill(0);}
    std::array<uint64_t,5> qaFineLocalCountsForTesting() const noexcept {return qaFineLocalCounts;}''')
hdr.write_text(s)
s=src.read_text()
s=once(s,'    qaWarpControlEnabled=std::getenv("INFINITY_QA_WARP_CONTROL_SLEW")!=nullptr;','''    qaWarpControlEnabled=std::getenv("INFINITY_QA_WARP_CONTROL_SLEW")!=nullptr;
    qaFineDependencies=std::getenv("INFINITY_QA_FINE_DEPENDENCIES")!=nullptr;''')
s=once(s,'    bool localAttackDependency=false,localCutoffDependency=false;','''    bool localAttackDependency=false,localCutoffDependency=false;
    bool localMixDependency=false,localResDependency=false,localNoiseDependency=false;
    std::array<bool,2> localWidthDependency{};
    const bool fineDependencies=legacyDependencies&&researchWarp&&qaFineDependencies;''')
s=once(s,'        else if(legacyDependencies&&dst==1)localCutoffDependency=true;','''        else if(legacyDependencies&&dst==1)localCutoffDependency=true;
        else if(fineDependencies&&dst==8)localMixDependency=true;
        else if(fineDependencies&&dst==10)localResDependency=true;
        else if(fineDependencies&&dst==11)localNoiseDependency=true;
        else if(fineDependencies&&(dst==12||dst==13))localWidthDependency[size_t(dst-12)]=true;''')
s=once(s,'    localCutoffDependency=localMotionOnly&&localCutoffDependency;','''    localCutoffDependency=localMotionOnly&&localCutoffDependency;
    localMixDependency=localMotionOnly&&localMixDependency;
    localResDependency=localMotionOnly&&localResDependency;
    localNoiseDependency=localMotionOnly&&localNoiseDependency;
    for(auto& width:localWidthDependency)width=localMotionOnly&&width;''')
s=once(s,'const bool sharedNoise=shareControls&&levelRouteCounts[0]==0;','const bool sharedNoise=shareControls&&!localNoiseDependency&&levelRouteCounts[0]==0;')
s=once(s,'const float voiceRes=!shareNoteControls?','const float voiceRes=(!shareNoteControls||localResDependency)?')
s=once(s,'const float baseMix=!shareNoteControls?','const float baseMix=(!shareNoteControls||localMixDependency)?')
s=once(s,'const auto bodyMix=shareNoteControls&&transitionAmount==0?','const auto bodyMix=shareNoteControls&&!localMixDependency&&transitionAmount==0?')
s=once(s,'const float voiceWidth1=!shareNoteControls?','const float voiceWidth1=(!shareNoteControls||localWidthDependency[0])?')
s=once(s,'const float voiceWidth2=!shareNoteControls?','const float voiceWidth2=(!shareNoteControls||localWidthDependency[1])?')
# Count only actual differing local fields on proven shared note path, outside timed passes.
s=once(s,'const float voiceWidth2=(!shareNoteControls||localWidthDependency[1])?juce::jlimit(0.0f,1.0f,width2+.5f*movingModulation[13]):noteControls.widthB;','''const float voiceWidth2=(!shareNoteControls||localWidthDependency[1])?juce::jlimit(0.0f,1.0f,width2+.5f*movingModulation[13]):noteControls.widthB;
            if(diagnosticCountLegacyDependencies&&fineDependencies&&shareNoteControls){
                if(localMixDependency&&baseMix!=noteControls.baseMix)++qaFineLocalCounts[0];
                if(localResDependency&&voiceRes!=noteControls.resonance)++qaFineLocalCounts[1];
                if(localWidthDependency[0]&&voiceWidth1!=noteControls.widthA)++qaFineLocalCounts[2];
                if(localWidthDependency[1]&&voiceWidth2!=noteControls.widthB)++qaFineLocalCounts[3];
            }''')
s=once(s,'            if(voiceNoise>0.0f){','''            if(diagnosticCountLegacyDependencies&&fineDependencies&&shareNoteControls&&localNoiseDependency&&
                voiceNoise>0.f&&movingModulation[11]!=sharedMovingModulation[11])++qaFineLocalCounts[4];
            if(voiceNoise>0.0f){''')
src.write_text(s)
s=test.read_text()
s=once(s,'||scenario==46||scenario==47;','||scenario==46||scenario==47||scenario==48||scenario==49;')
s=once(s,'if(scenario==44||scenario==45||scenario==46||scenario==47){','if(scenario==44||scenario==45||scenario==46||scenario==47||scenario==48||scenario==49){')
s=once(s,'if((scenario==44||scenario==46||scenario==47)&&std::getenv','if((scenario==44||scenario==46||scenario==47||scenario==48||scenario==49)&&std::getenv')
s=once(s,'                if(scenario==47){','                if(scenario==47||scenario==48||scenario==49){')
s=once(s,'                    set("modRoute5_0",8);set("modDepth5_0",.14f);','''                    set("modRoute5_0",8);set("modDepth5_0",.14f);
                    if(scenario>=48){
                        set("modRoute5_1",12);set("modDepth5_1",.14f);
                        set("modRoute5_2",13);set("modDepth5_2",.17f);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Enabled"),1);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Mode"),1);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Mono"),0);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Sync"),0);
                        set(SpaceInfinityProcessor::lfoParameterId(2,"Speed"),.31f);
                        set("modRoute6_0",10);set("modDepth6_0",.14f);
                        set("modRoute6_1",11);set("modDepth6_1",.09f);
                        // Sustain is deliberately not supported by this proof.
                        if(scenario==49){set("modRoute6_2",16);set("modDepth6_2",.13f);}
                    }''')
s=once(s,'if((scenario==44||scenario==45||scenario==47)&&i%4==0){','if((scenario==44||scenario==45||scenario==47||scenario==48||scenario==49)&&i%4==0){')
s=once(s,'||scenario==46||scenario==47)&&(peakActive','||scenario==46||scenario==47||scenario==48||scenario==49)&&(peakActive')
s=once(s,'            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,47,0,.75f,true);','''            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,47,0,.75f,true);
        if(rateMultiplier==1&&std::getenv("INFINITY_QA_WARP_PARTIAL_SUITE"))for(int scenario:{48,49})
            measure(std::getenv("INFINITY_CLEAN_WARP_HOST96")?96000:48000,std::getenv("INFINITY_CLEAN_WARP_HOST96")?256:128,16,8,scenario,0,.75f,true);''')
s=once(s,'            for(auto value:p->qaWarpSlewCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));','''            for(auto value:p->qaWarpSlewCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\nQA_FINE_LOCAL_COUNTS,%d",scenario);
            for(auto value:p->qaFineLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));''')
test.write_text(s)
print("Exact fine dependency (packet rejected) anchors verified.")
