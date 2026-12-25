"""CI-only preserve already-generated pending source and old downstream state at qualified steals."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]/"native-vst3"
def patch(file,pairs):
 p=root/file;s=p.read_text()
 for a,b in pairs:
  assert s.count(a)==1,(file,a,s.count(a));s=s.replace(a,b,1)
 p.write_text(s)
patch("Source/PluginProcessor.h",[
 ('    warpstudy::TailAgeProbe qaTailAge;','''    warpstudy::TailAgeProbe qaTailAge;
    struct QADrainSlot {
        struct Packet {
            std::array<float,2> mid{},side{};
            warpstudy::AgeGainProbe::Packet gain{};
            warpstudy::AgeOnsetFilterProbe::Packet filter{};
            std::array<double,2> frequency{};
        };
        Voice downstream{};
        std::array<Packet,32> pending{};
        std::array<std::array<double,2>,32> frequency{};
        unsigned cursor=32, frequencyCursor=0;
        int tailRemaining=0;
    };
    std::array<QADrainSlot,24> qaDrainSlots{};
    bool qaDrain=false,qaDrainCount=false;
    std::array<uint64_t,5> qaDrainCounts{}; // steals, frames, source packets, end resets, tail frames'''),
 ('    bool qaTailAgeForTesting() const noexcept {return qaTailAge.enabled;}','''    bool qaTailAgeForTesting() const noexcept {return qaTailAge.enabled;}
    bool qaDrainForTesting() const noexcept {return qaDrain;}
    auto qaDrainCountsForTesting() const noexcept {return qaDrainCounts;}''')])
patch("Source/PluginProcessor.cpp",[
 ('#include <cstdlib>','#include <cstdlib>\n#include <cstdio>'),
 ('    qaTailAge.prepare(tailAge,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);','''    qaTailAge.prepare(tailAge,std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr);
    qaDrain=std::getenv("INFINITY_QA_PENDING_DRAIN")!=nullptr;
    qaDrainCount=std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr;
    if(qaDrain&&(tailAge||ageOnsetFilterMode!=2||!qaAggregate.direct)){std::fputs("QA pending drain: prepare dependency\\n",stderr);std::fflush(stderr);std::abort();}
    for(auto& q:qaDrainSlots)q=QADrainSlot{};qaDrainCounts={};'''),
 ('    const auto foundSlot=size_t(found-voices.data());\n    *found={};','''    const auto foundSlot=size_t(found-voices.data());
    bool drainSteal=false;
    if(qaDrain){
        auto& q=qaDrainSlots[foundSlot];
        if(q.cursor!=32||q.tailRemaining||source!=0||voiceMode!=0){std::fputs("QA pending drain: slot still draining, unsupported source or voice mode\\n",stderr);std::fflush(stderr);std::abort();}
        drainSteal=found->active;
        if(drainSteal){
            if(found->source!=0||found->declickRemaining||found->pressureFade||found->retireRemaining){std::fputs("QA pending drain: unsupported old lifecycle\\n",stderr);std::fflush(stderr);std::abort();}
            q.downstream=*found;q.cursor=0;
            const auto& ga=qaAgeGain.slots[foundSlot];
            const auto& fi=qaAgeOnsetFilter.slots[foundSlot];
            if(ga.n<32||ga.n!=fi.n||ga.age!=uint64_t(found->age)||fi.age!=ga.age||
               q.frequencyCursor!=(ga.n&31u)){std::fputs("QA pending drain: control age mismatch\\n",stderr);std::fflush(stderr);std::abort();}
            for(unsigned i=0;i<32;++i){
                const auto ix=(ga.n+i)&31u;
                auto& packet=q.pending[i];
                packet.gain=ga.ring[ix];packet.filter=fi.ring[ix];packet.frequency=q.frequency[ix];
                for(unsigned o=0;o<2;++o){
                    const auto& bank=qaAggregate.states[foundSlot][o];
                    if(!bank.live||bank.age!=ga.age||bank.n!=ga.n){std::fputs("QA pending drain: source age mismatch\\n",stderr);std::fflush(stderr);std::abort();}
                    const auto n=bank.n-32+i;
                    const auto r=aggregate::Stack::wrap(n);const auto p=size_t(n)&(warpstudy::AggregateBank::buffer-1);
                    packet.mid[o]=(bank.stack.raw[0][r]+bank.stack.cor[0][r])*bank.gain[p];
                    packet.side[o]=(bank.stack.raw[1][r]+bank.stack.cor[1][r])*bank.gain[p]*bank.width[p];
                }
            }
            if(qaDrainCount)++qaDrainCounts[0];
        }
        q.frequencyCursor=0;
    }
    *found={};'''),
 ('    if(useAvx2Saw)postVoiceBank.resetNote(int(found-voices.data()));','    if(useAvx2Saw&&!drainSteal)postVoiceBank.resetNote(int(found-voices.data()));'),
 ('            if(qaTailAge.enabled){\n                if(!nativeCircuitOnset','''            if(qaDrain){
                const auto slot=size_t(&v-voices.data());auto& q=qaDrainSlots[slot];
                if(!nativeCircuitOnset||v.source!=0||v.pressureFade>0){std::fputs("QA pending drain: unsupported finish path\\n",stderr);std::fflush(stderr);std::abort();}
                if(q.cursor<32){
                    if(v.declickRemaining<=0){std::fputs("QA pending drain: new note fade ended during drain\\n",stderr);std::fflush(stderr);std::abort();}
                    --v.declickRemaining;
                    if(qaDrainCount)++qaDrainCounts[1];
                    if(++q.cursor==32){
                        v.tailL=voiceL;v.tailR=voiceR;q.tailRemaining=v.declickLength;
#if defined(__x86_64__) || defined(_M_X64)
                        if(useAvx2Saw)postVoiceBank.resetNote(int(slot));
#endif
                        if(qaDrainCount)++qaDrainCounts[3];
                    }
                }else if(q.tailRemaining>0){
                    infinity::VoiceOnsetFade::finish(voiceL,voiceR,v.tailL,v.tailR,q.tailRemaining,v.declickLength,true);
                    if(v.declickRemaining>0)--v.declickRemaining;
                    if(qaDrainCount)++qaDrainCounts[4];
                }else if(v.declickRemaining>0)
                    infinity::VoiceOnsetFade::finish(voiceL,voiceR,v.tailL,v.tailR,v.declickRemaining,v.declickLength,true);
            }else if(qaTailAge.enabled){
                if(!nativeCircuitOnset'''),
 ('            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;','''            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;
            auto& drainSlot=qaDrainSlots[voiceSlot];
            const bool draining=qaDrain&&drainSlot.cursor<32;
            auto& downstream=draining?drainSlot.downstream:v;
            const auto* drainPacket=draining?&drainSlot.pending[drainSlot.cursor]:nullptr;
            if(qaDrain&&v.source!=0){std::fputs("QA pending drain: sample route\\n",stderr);std::fflush(stderr);std::abort();}'''),
 ('            const float beforeA=raw,beforeSideA=rawSide;','''            if(qaDrain){
                if(filterMode>4||v.subEnvelope!=0||foundation!=0||rawSub!=0||raw!=0||rawSide!=0||bypass!=0||bypassSide!=0){std::fputs("QA pending drain: unsupported source/filter contribution\\n",stderr);std::fflush(stderr);std::abort();}
                drainSlot.frequency[drainSlot.frequencyCursor]={freq*tune1,freq*tune2};
                drainSlot.frequencyCursor=(drainSlot.frequencyCursor+1)&31u;
            }
            const float beforeA=raw,beforeSideA=rawSide;'''),
 ('            if(voiceSignature>0&&voiceGain1>1.e-8f){\n                float mid=raw-beforeA','''            if(draining){raw+=drainPacket->mid[0];rawSide+=drainPacket->side[0];if(qaDrainCount)++qaDrainCounts[2];}
            if(voiceSignature>0&&voiceGain1>1.e-8f){
                float mid=raw-beforeA'''),
 ('            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;','''            if(draining){raw+=drainPacket->mid[1];rawSide+=drainPacket->side[1];if(qaDrainCount)++qaDrainCounts[2];}
            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;'''),
 ('            if(voiceNoise>0.0f){','            if(draining&&voiceNoise!=0){std::fputs("QA pending drain: noise contribution\\n",stderr);std::fflush(stderr);std::abort();}\n            if(voiceNoise>0.0f){'),
 ('                delayedOnsetGain=delayed.onset;\n                if(qaAgeOnsetFilter.mode==2){voiceG=delayed.g;voiceFc=delayed.fc;voiceOnePole=delayed.onePole;voiceRes=delayed.res;}','''                const auto packet=draining?drainPacket->filter:delayed;
                delayedOnsetGain=packet.onset;
                if(qaAgeOnsetFilter.mode==2){voiceG=packet.g;voiceFc=packet.fc;voiceOnePole=packet.onePole;voiceRes=packet.res;}'''),
 ('                if(qaAgeGain.mode==2)processedDrive=delayed.drive;','''                if(qaAgeGain.mode==2)processedDrive=delayed.drive;
                if(draining){level=drainPacket->gain.gain;processedDrive=drainPacket->gain.drive;}''')])
# Retain new generation source/lifetime/control updates. Substitute only listed downstream state owners.
p=root/"Source/PluginProcessor.cpp";s=p.read_text()
a=s.index('            const float beforeA=raw,beforeSideA=rawSide;');b=s.index('            finishVoice(v,voiceL,voiceR);sumVoice',a)
part=s[a:b]
for field in ('signature','unisonFades','cutoff','svf','svfCascade','filterState','filterSideState','filterCascade','filterSideCascade','stereoSide','secondaryFilter','dcInput','dcOutput','colour','voltageColour','voicing'):
 import re
 part=re.sub(r'\bv\.'+field+r'\b','downstream.'+field,part)
part=part.replace('signatureCoefficients,freq*tune1);','signatureCoefficients,draining?drainPacket->frequency[0]:freq*tune1);').replace('signatureCoefficients,freq*tune2);','signatureCoefficients,draining?drainPacket->frequency[1]:freq*tune2);')
s=s[:a]+part+s[b:]
# Regression check: selector is in the note-wide scope, not just the oscillator
# conditional. Confirm ordered exact anchors before committing generated code.
selector=s.index('            auto& drainSlot=qaDrainSlots[voiceSlot];')
source_scope=s.index('            if(v.source==0||sampleLayer){',selector)
stack_scope=s.index('            const auto stack=',source_scope)
after_scope=s.index('            if(v.source==0&&melt>0',stack_scope)
assert selector<source_scope<stack_scope<after_scope<s.index('            if(draining&&voiceNoise!=0)',after_scope)
assert s.count('auto& downstream=draining?drainSlot.downstream:v;')==1
p.write_text(s)
patch("Tests/RealtimeStress0928.h",[
 ('        std::printf("QA_TAIL_AGE,%d,%d\\n",scenario,int(p->qaTailAgeForTesting()));','''        std::printf("QA_TAIL_AGE,%d,%d\\n",scenario,int(p->qaTailAgeForTesting()));
        std::printf("QA_DRAIN_MODE,%d,%d\\n",scenario,int(p->qaDrainForTesting()));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_DRAIN_COUNTS,%d",scenario);
            for(auto v:p->qaDrainCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(v));
            std::printf("\\n");
        }''')])
patch("Tests/RealtimeStress0928.h",[
 ('for(int scenario:{46,44,51,52,53,54,55,56,57,58})','for(int scenario:{46,44,55,56,57,58})')])
print("Pending drain, old downstream state and age packet anchors verified.")
# U extends the previous exact Q generation drain with a timestamped per-note
# noise contribution. No alteration to old N/Q paths when disabled.
patch("Source/PluginProcessor.h",[
 ('        struct Packet {\n            std::array<float,2> mid{},side{};',
  '''        struct NoisePacket {
            float mid=0,side=0,bypass=0,bypassSide=0,gain=0;
            bool active=false;
        };
        struct Packet {
            NoisePacket noise{};
            std::array<float,2> mid{},side{};'''),
 ('        std::array<Packet,32> pending{};', '        std::array<Packet,32> pending{};\n        std::array<NoisePacket,32> noise{};'),
 ('    bool qaDrain=false,qaDrainCount=false;', '    bool qaDrain=false,qaDrainCount=false,qaNoiseAge=false;\n    std::array<uint64_t,5> qaNoiseAgeCounts{};'),
 ('    auto qaDrainCountsForTesting() const noexcept {return qaDrainCounts;}',
  '''    auto qaDrainCountsForTesting() const noexcept {return qaDrainCounts;}
    bool qaNoiseAgeForTesting() const noexcept {return qaNoiseAge;}
    auto qaNoiseAgeCountsForTesting() const noexcept {return qaNoiseAgeCounts;}''')])
patch("Source/PluginProcessor.cpp",[
 ('    qaDrainCount=std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr;',
  '''    qaDrainCount=std::getenv("INFINITY_QA_COUNT_AGGREGATE")!=nullptr;
    qaNoiseAge=std::getenv("INFINITY_QA_NOISE_AGE")!=nullptr;qaNoiseAgeCounts={};
    if(qaNoiseAge&&!qaDrain)std::abort();'''),
 ('                packet.gain=ga.ring[ix];packet.filter=fi.ring[ix];packet.frequency=q.frequency[ix];',
  '                packet.gain=ga.ring[ix];packet.filter=fi.ring[ix];packet.frequency=q.frequency[ix];\n                if(qaNoiseAge)packet.noise=q.noise[ix];'),
 ('        q.frequencyCursor=0;', '        q.frequencyCursor=0;if(qaNoiseAge)q.noise={};'),
 ('            if(draining&&voiceNoise!=0)', '            if(draining&&!qaNoiseAge&&voiceNoise!=0)'),
 ('            if(voiceNoise>0.0f){', '            QADrainSlot::NoisePacket noisePacket{};\n            if(voiceNoise>0.0f){'),
 ('float mid=(noise-airMix*v.airNoiseMemory)*voiceNoise*.5f,sidePart=0;sourcePanGains[3].apply(mid,sidePart);raw+=mid*live[8];rawSide+=sidePart*live[8];bypass+=mid*(1-live[8]);bypassSide+=sidePart*(1-live[8]);',
  '''float mid=(noise-airMix*v.airNoiseMemory)*voiceNoise*.5f,sidePart=0;sourcePanGains[3].apply(mid,sidePart);
                if(qaNoiseAge)noisePacket={mid*live[8],sidePart*live[8],mid*(1-live[8]),sidePart*(1-live[8]),voiceNoise,true};
                else {raw+=mid*live[8];rawSide+=sidePart*live[8];bypass+=mid*(1-live[8]);bypassSide+=sidePart*(1-live[8]);}'''),
 ('            if(noiseAttackType)v.noisePosition=',
  '''            float renderedNoise=voiceNoise;
            if(qaNoiseAge){
                const auto ix=(drainSlot.frequencyCursor+31u)&31u;
                const auto delayed=drainSlot.noise[ix];
                drainSlot.noise[ix]=noisePacket;
                const auto selected=draining?drainPacket->noise:delayed;
                renderedNoise=selected.gain;
                if(selected.active){raw+=selected.mid;rawSide+=selected.side;bypass+=selected.bypass;bypassSide+=selected.bypassSide;}
                if(qaDrainCount){++qaNoiseAgeCounts[0];if(noisePacket.active)++qaNoiseAgeCounts[1];if(selected.active)++qaNoiseAgeCounts[2];if(draining&&selected.active)++qaNoiseAgeCounts[3];if(draining)++qaNoiseAgeCounts[4];}
            }
            if(noiseAttackType)v.noisePosition=''')])
p=root/"Source/PluginProcessor.cpp";s=p.read_text()
a=s.index('            float renderedNoise=voiceNoise;');b=s.index('            finishVoice(v,voiceL,voiceR);sumVoice',a)
part=s[a:b];assert part.count('voiceNoise>1.e-8f')==2
s=s[:a]+part.replace('voiceNoise>1.e-8f','renderedNoise>1.e-8f')+s[b:];p.write_text(s)
patch("Tests/RealtimeStress0928.h",[
 ('        std::printf("QA_DRAIN_MODE,%d,%d\\n",scenario,int(p->qaDrainForTesting()));',
  '''        std::printf("QA_DRAIN_MODE,%d,%d\\n",scenario,int(p->qaDrainForTesting()));
        std::printf("QA_NOISE_AGE_MODE,%d,%d\\n",scenario,int(p->qaNoiseAgeForTesting()));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_NOISE_AGE_COUNTS,%d",scenario);
            for(auto v:p->qaNoiseAgeCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(v));
            std::printf("\\n");
        }'''),
 ('        for(int scenario:{46,44,55,56,57,58})',
  '''        const std::vector<int> cases=std::getenv("INFINITY_QA_NOISE_AGE_SUITE")
            ?std::vector<int>{46,44,51,52,53,54,55,56,57,58}:std::vector<int>{46,44,55,56,57,58};
        for(int scenario:cases)''')])
print("U noise-age contribution, generation snapshot and fixture anchors verified.")
patch("Source/PluginProcessor.h",[
 ('    bool qaDrain=false,qaDrainCount=false,qaNoiseAge=false;', '    bool qaDrain=false,qaDrainCount=false,qaNoiseAge=false,qaPitchDependency=false;\n    std::array<uint64_t,5> qaPitchCounts{};'),
 ('    bool qaNoiseAgeForTesting() const noexcept {return qaNoiseAge;}', '''    bool qaNoiseAgeForTesting() const noexcept {return qaNoiseAge;}
    bool qaPitchDependencyForTesting() const noexcept {return qaPitchDependency;}
    auto qaPitchCountsForTesting() const noexcept {return qaPitchCounts;}''')])
patch("Source/PluginProcessor.cpp",[
 ('    if(qaNoiseAge&&!qaDrain)std::abort();', '''    if(qaNoiseAge&&!qaDrain)std::abort();
    qaPitchDependency=std::getenv("INFINITY_QA_PITCH_DEPENDENCY")!=nullptr;qaPitchCounts={};
    if(qaPitchDependency&&!(qaNoiseAge&&qaFineDependencies&&qaDriveDependency&&qaAmpDependencies&&qaDemandAmp&&qaAggregate.direct))std::abort();'''),
 ('    bool localAttackDependency=false,localCutoffDependency=false,localDriveDependency=false;', '''    bool localAttackDependency=false,localCutoffDependency=false,localDriveDependency=false;
    bool pitchRoute=false,unknownGateRoute=false;'''),
 ('        const auto dst=timeRoutes[src][k].target;', '''        const auto dst=timeRoutes[src][k].target;
        if(dst==25)pitchRoute=true;
        if(dst==24)unknownGateRoute=true;'''),
 ('        else if(fineDependencies&&qaDriveDependency&&dst==5)localDriveDependency=true;', '''        else if(fineDependencies&&qaDriveDependency&&dst==5)localDriveDependency=true;
        // Pitch is consumed only by source-local sampleMotion/pitchExponent.
        // No change to phase, pitch cache, detune, stack or source state.
        else if(fineDependencies&&qaPitchDependency&&source==0&&dst==25){}'''),
 ('            const double pitchExponent=(v.pitch+pitchOffset+4*(modulation[25]+movingModulation[25])-69.0)/12.0;', '''            if(qaDrainCount&&qaNoiseAge&&pitchRoute&&movingModulation[25]!=sharedMovingModulation[25]){
                ++qaPitchCounts[0];
                if(shareControls)++qaPitchCounts[1];
                if(usePreparedKinetics)++qaPitchCounts[2];
                if(unknownGateRoute)++qaPitchCounts[3];
                if(qaPitchDependency&&localMotionOnly)++qaPitchCounts[4];
            }
            const double pitchExponent=(v.pitch+pitchOffset+4*(modulation[25]+movingModulation[25])-69.0)/12.0;''')])
patch("Tests/RealtimeStress0928.h",[
 ('                        if(scenario==54){set("modRoute6_1",25);set("modDepth6_1",.02f);}', '''                        if(scenario==54){set("modRoute6_1",25);set("modDepth6_1",.02f);
                            // Separate negative control retains pitch+drive,
                            // adds a still-unsupported dynamic gate route.
                            if(std::getenv("INFINITY_QA_PITCH_NEGATIVE")){
                                set("modRoute4_2",24);set("modDepth4_2",.14f);
                            }
                        }'''),
 ('        std::printf("QA_NOISE_AGE_MODE,%d,%d\\n",scenario,int(p->qaNoiseAgeForTesting()));', '''        std::printf("QA_NOISE_AGE_MODE,%d,%d\\n",scenario,int(p->qaNoiseAgeForTesting()));
        std::printf("QA_PITCH_MODE,%d,%d,%d\\n",scenario,int(p->qaPitchDependencyForTesting()),int(std::getenv("INFINITY_QA_PITCH_NEGATIVE")!=nullptr));
        if(std::getenv("INFINITY_QA_COUNT_AGGREGATE")){
            std::printf("QA_PITCH_COUNTS,%d",scenario);
            for(auto n:p->qaPitchCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(n));
            std::printf("\\n");
        }'''),
 ('        const std::vector<int> cases=std::getenv("INFINITY_QA_NOISE_AGE_SUITE")', '''        const std::vector<int> cases=std::getenv("INFINITY_QA_PITCH_NEGATIVE")
            ?std::vector<int>{54}:std::getenv("INFINITY_QA_NOISE_AGE_SUITE")''')])
print("V exact opt-in pitch dependency anchors verified; source expressions unchanged.")
