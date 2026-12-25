"""CI-only exact H source routing/direct phase and I demand-driven amp proof."""
from pathlib import Path
import shutil,hashlib
root=Path(__file__).resolve().parents[1]
src=root/'native-vst3/Source';test=root/'native-vst3/Tests/RealtimeStress0928.h'
def once(s,a,b):
    assert s.count(a)==1,(s.count(a),a)
    return s.replace(a,b,1)
# Keep the original G route selectable in the same binary. New files are
# exact local prototypes based on the earlier injected aggregate implementation.
parent_hashes={
    'Aggregate.h':'a6e63540444de518af7a1f4a7f899a2a8cfc0f16cca3fb64f3a480afcb8695ff',
    'AggregateStorage.h':'ad70e5f65d289e8e9525e611894342b53023f400621847f3255bde04ea346a66',
    'AggregateBank.h':'790507072a15594365ebda3b7fba58a9d9251798b96c11b5276dfaaf3514d8e8',
    'AggregateBank.cpp':'56044066bceb18af65679a0813b73e8204acc39cd3b9d5ca8b4fd2142be1da1b'}
for name,digest in parent_hashes.items():
    assert hashlib.sha256((src/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()==digest,name
    shutil.copyfile(root/'scripts/research-aggregate-direct-0928'/name,src/name)
h=src/'PluginProcessor.h';s=h.read_text()
s=once(s,'    bool qaAmpDependencies=false;', '''    bool qaAmpDependencies=false,qaDemandAmp=false;
    std::array<uint64_t,4> qaDemandAmpCounts{};''')
s=once(s,'qaAmpLocalCounts.fill(0);}','qaAmpLocalCounts.fill(0);qaDemandAmpCounts.fill(0);}')
s=once(s,'    bool qaAmpDependenciesForTesting() const noexcept {return qaAmpDependencies;}', '''    bool qaAmpDependenciesForTesting() const noexcept {return qaAmpDependencies;}
    bool qaDirectForTesting() const noexcept {return qaAggregate.direct;}
    bool qaDemandAmpForTesting() const noexcept {return qaDemandAmp;}
    auto qaDemandAmpCountsForTesting() const noexcept {return qaDemandAmpCounts;}''')
h.write_text(s)
p=src/'PluginProcessor.cpp';s=p.read_text()
s=once(s,'    qaAmpDependencies=std::getenv("INFINITY_QA_AMP_DEPENDENCIES")!=nullptr;', '''    qaAmpDependencies=std::getenv("INFINITY_QA_AMP_DEPENDENCIES")!=nullptr;
    qaAggregate.direct=std::getenv("INFINITY_QA_AGGREGATE_DIRECT")!=nullptr;
    qaDemandAmp=std::getenv("INFINITY_QA_DEMAND_AMP")!=nullptr;
    if((qaAggregate.direct&&!(qaAggregate.enabled&&qaAggregate.candidate&&qaAmpDependencies))||
       (qaDemandAmp&&!qaAggregate.direct))std::abort();''')
# The old aggregate branch already fails closed for every other route.
# Specialize before evaluating unused native-edge, sparse and mip paths.
# For warp 2/3 compactFrame and sparseEligible must be false; keep the
# original sparse flush if the block-level state requests one.
s=once(s,'                const auto oscIndex=size_t(oscillator);\n                // Native-rate quality probe', '''                const auto oscIndex=size_t(oscillator);
#if defined(__x86_64__) || defined(_M_X64)
                if(qaAggregate.direct){
                    const bool probe=researchWarp&&cleanVco&&shape==0&&(warp==2||warp==3)&&scan==0.f&&
                        (!manualUnison||(wtSpread[oscIndex]==0.f&&warpSpread[oscIndex]==0.f))&&std::isfinite(amount);
                    if(!probe||!sharedUnison||count<=1||gain==0.f||!useAvx2Saw||!(rate>1.e-12&&rate<.1)||!(width>0.f))
                        std::abort();
                    if(sparseEligibleBlock[oscIndex])sparseOscWork.flushOne(oscIndex,voiceSlot,phaseBank.data(),true);
                    const auto& geometry=stackGeometry[oscIndex];
                    const float spreadDelta=voiceDetune-smoothedDetune;
                    const float widthBalance=voiced&&count>1?(width==baseStackWidth[oscIndex]?baseStackWidthGain[oscIndex]:1/std::sqrt(1+width*width*geometry.spreadPower)):1.f;
                    const float stackLevel=gain*widthBalance*stackInverseNorm[oscIndex];
                    const double detuneOffset=0.5198603854*spreadDelta*detuneScale;
                    const double offsetBound=std::abs(detuneOffset)*stackMaxSpread[oscIndex];
                    if(geometry.total!=16||!(stackLevel*stackMinWeight[oscIndex]>0.f)||
                       !(offsetBound<.99&&rate*(1.+offsetBound)<511.*unisonRateRamps[oscIndex].topMipRateLimit()))
                        std::abort();
                    qaAggregate.render(int(voiceSlot),oscillator,uint64_t(v.age),phaseBank.data(),rates.data(),geometry.spread.data(),
                        rate,detuneOffset,warp,juce::jlimit(0.f,1.f,amount),stackLevel,width,raw,rawSide);
                    rememberWarp();return;
                }
#endif
                // Native-rate quality probe''')
# H keeps the same envelope code; I only avoids a local duration exponential
# when the actual existing prepared curved envelope cannot consume it.
# Other envelopes, unsupported note-local dependencies and all state updates
# remain on the exact G path. A released musical-tail always needs release.
a='            const bool usePreparedKinetics=(staticNoteControls||motionIndependentKinetics)&&voiceWork.count>=4;'
assert s.count(a)==1
s=s.replace(a+'\n','',1)
s=once(s,'            const bool calculateRelease=!shareNoteControls||localReleaseDependency;',a+'''
            const bool demandProof=qaDemandAmp&&shareNoteControls&&usePreparedKinetics&&curvedAmpActive;
            const bool needsDecay=!v.released&&v.curvedAmp.stage==1;
            const bool needsRelease=v.released||v.curvedAmp.stage==3;
            const bool calculateRelease=!shareNoteControls||(localReleaseDependency&&(!demandProof||needsRelease));
            const bool calculateDecay=!shareNoteControls||(localDecayDependency&&(!demandProof||needsDecay));
            if(diagnosticCountLegacyDependencies&&demandProof){
                if(localDecayDependency)++qaDemandAmpCounts[needsDecay?0:1];
                if(localReleaseDependency)++qaDemandAmpCounts[needsRelease?2:3];
            }''')
s=once(s,'const float voiceDecayStep=(!shareNoteControls||localDecayDependency)?','const float voiceDecayStep=calculateDecay?')
p.write_text(s)
s=test.read_text()
s=once(s,'        std::printf("QA_AMP_DEPENDENCIES,%d,%d\\n",scenario,int(p->qaAmpDependenciesForTesting()));','''        std::printf("QA_AMP_DEPENDENCIES,%d,%d\\n",scenario,int(p->qaAmpDependenciesForTesting()));
        std::printf("QA_AGG_DIRECT_DEMAND,%d,%d,%d\\n",scenario,int(p->qaDirectForTesting()),int(p->qaDemandAmpForTesting()));''')
s=once(s,'            for(auto value:p->qaAmpLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));','''            for(auto value:p->qaAmpLocalCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));
            std::printf("\\nQA_AMP_DEMAND_COUNTS,%d",scenario);
            for(auto value:p->qaDemandAmpCountsForTesting())std::printf(",%llu",static_cast<unsigned long long>(value));''')
test.write_text(s)
print("Verified narrow direct aggregate dispatch and stage-consumed local envelope field anchors.")
