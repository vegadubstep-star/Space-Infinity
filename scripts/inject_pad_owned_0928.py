"""CI-only owned full-rate poly note tile and optional nonblocking workers.
Requires exact mode15 injection. Original mode15 and all ordinary routes stay.
No worker can capture a processor pointer, host buffer, media snapshot or
canonical note. Only static built-in source assets are eligible.
"""
from pathlib import Path
import re
root=Path('native-vst3')
def replace(p,a,b):
    p=root/p;s=p.read_text();assert s.count(a)==1,(p,a,s.count(a));p.write_text(s.replace(a,b))
replace('Source/PluginProcessor.h','#include "PostVoiceSoA.h"','#include "PostVoiceSoA.h"\n#include "PadOwnedPool0928.h"')
replace('Source/PluginProcessor.h','    bool diagnosticPadFrameBank=false,diagnosticPadNoteTiles=false;', '''    bool diagnosticPadFrameBank=false,diagnosticPadNoteTiles=false;
#if defined(__x86_64__) || defined(_M_X64)
    bool diagnosticPadOwned=false,diagnosticPadWorkers=false;
    padowned0928::Probe diagnosticPadWorkerProbe=nullptr;
    std::unique_ptr<padowned0928::Pool> padOwnedPool;
    std::array<uint64_t,8> padOwnedCounts{};
#endif''')
replace('Source/PluginProcessor.h','    auto padNoteTileCountsForTesting() const noexcept {return diagnosticPadNoteTileCounts;}', '''    auto padNoteTileCountsForTesting() const noexcept {return diagnosticPadNoteTileCounts;}
#if defined(__x86_64__) || defined(_M_X64)
    void usePadOwnedForTesting(bool owned,bool workers,padowned0928::Probe probe) noexcept {
        diagnosticPadOwned=owned;diagnosticPadWorkers=workers;diagnosticPadWorkerProbe=probe;padOwnedCounts={};
    }
    void finishPadOwnedForTesting() noexcept {if(padOwnedPool)padOwnedPool->stop();}
    auto padOwnedCountsForTesting() const noexcept {return padOwnedCounts;}
    unsigned padWorkerThreadsForTesting() const noexcept {return padOwnedPool?padOwnedPool->threadCount():0u;}
    auto padWorkerCountsForTesting() const noexcept {
        return padOwnedPool?padOwnedPool->workerStats():std::array<uint64_t,5>{};
    }
#endif''')
replace('Source/PluginProcessor.cpp','void SpaceInfinityProcessor::prepareToPlay(double sampleRate,int maxSamples){',
'''void SpaceInfinityProcessor::prepareToPlay(double sampleRate,int maxSamples){
#if defined(__x86_64__) || defined(_M_X64)
    padOwnedPool.reset();
    if(diagnosticPadWorkers){
        const unsigned cores=std::thread::hardware_concurrency();
        padOwnedPool=std::make_unique<padowned0928::Pool>(cores>1?std::min(5u,cores-1):0u,diagnosticPadWorkerProbe);
    }
#endif''')
# Immutable, compact exact foundation data; no copied smoother or filter state.
p=root/'Source/LowWeight.h'
low=p.read_text()
first=low.index('    float addFoundation(')
last=low.index('    float processCentre(',first)
method=low[first:last]
snap=('    struct FoundationRead {\n'
      '        static constexpr size_t tableSize=512;\n'
      '        std::array<float,tableSize+1> sine{};\n'
      '        double rate=48000;\n'+method+
      '    };\n'
      '    FoundationRead foundationRead() const noexcept {return {sine,rate};}\n')
low=low[:first]+snap+low[first:]
p.write_text(low)
# Copy the original scalar circuit verbatim into a compact owned stereo pair.
p=root/'Source/PostVoiceSoA.h'
post=p.read_text()
first=post.index('inline void scalarOne(')
last=post.index('#if defined(__x86_64__) || defined(_M_X64)\nvoid vectorBank',first)
ownedPost=('struct OwnedBank {\n'
           '    alignas(32) std::array<double,2> bass{},mud{},air{},dcIn{},dcOut{};\n'
           '    alignas(32) std::array<float,2> postDc{};\n'
           '    double rate=0,low=0,mid=0,high=0,dc=0;\n'
           '};\n'+post[first:last].replace('inline void scalarOne(Bank&','inline void scalarOwnedOne(OwnedBank&'))
post=post[:last]+ownedPost+post[last:]
p.write_text(post)

p=root/'Source/PluginProcessor.cpp';s=p.read_text()
a=s.index('    const auto noteTileStep=[&]'); b=s.index('\n    constexpr int noteTileCapacity=64;',a)
original=s[a:b]
body=original[original.index('{\n')+2:original.rindex('    };')]
def once(a,b):
    global body
    assert body.count(a)==1,(a,body.count(a))
    body=body.replace(a,b)
a1=body.index('            const double sampleCents=')
a2=body.index('            if(tileVoiceSource==0||sampleLayer){',a1)
sample=body[a1:a2]
pitch=sample[sample.index('            const float pitchOffset='):sample.index('            double playbackStep=')]
body=body[:a1]+pitch+'            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;\n'+body[a2:]
once('            if(voiceMode==1&&!v.released){monoGlideValid=true;monoGlidePitch=v.pitch;monoGlideChannel=v.channel;monoGlideSource=tileVoiceSource;}\n','')
body=body.replace('retireVoice(v);','v.active=false;') # impossible under guard: mandatory invariant fail
once('        auto& v=voices[voiceSlot];','''        auto& v=owned.voice;
        auto& sparseOscWork=owned.sparse;
        auto& postVoiceBank=owned.post;
        auto& legacyLocalCutoffCohort=owned.cutoffCohort;
        auto& diagnosticLegacyDependenciesCalls=owned.legacy;
        auto& diagnosticLegacyLodCalls=owned.lod;
        auto& diagnosticPadTableCounts=owned.tables;
        const auto countKernel=[&](int taps){if(trackKernels){++owned.kernelFrames;owned.kernelTaps+=uint64_t(taps);}};
        // Built-in shape guard means this empty table can never be read.
        // No actual media pointer/shared_ptr is captured by the owned step.
        const TableRenderState renderTable{};
        const bool nativeCircuitOnset=false;
        constexpr int renderOversampling=4;
        const float* compactMip=nullptr;
        const auto* rawTriangleRamp=static_cast<const std::remove_reference_t<decltype(infinity::nativeedge::rawTriangleRamp())>*>(nullptr);
        // These diagnostic routes are compile-time false in the real 4x tile.
        constexpr bool diagnosticCompactWide=false,diagnosticCompactMixed=false,diagnosticPreparedNativeEdge=false,
            diagnosticAdjacentNativeEdge=false,diagnosticRawTriangleVector=false;
        const std::array<bool,2> compactBoundsNeeded{},edgeInverseNeeded{};
        const std::array<double,2> compactMinRatio{},compactMaxRatio{};
        std::array<std::array<int,2>,24> compactTierHints{};
        const std::array<std::array<double,16>,2> edgeInverseRates{};
        const auto& noiseAttacks=infinity::NoiseTransients::instance();''')
body=body.replace('voiceWork.count','voiceCount')
body=body.replace('preparedNoteKinetics[voiceSlot]','owned.kinetics').replace('preparedNoteMask','owned.preparedMask')
body=body.replace('sparseOscWork.available(oscIndex,voiceSlot)','sparseOscWork.available(oscIndex,0)').replace('sparseOscWork.flushOne(oscIndex,voiceSlot,','sparseOscWork.flushOne(oscIndex,0,').replace('sparseOscWork.render(oscIndex,voiceSlot,','sparseOscWork.render(oscIndex,0,')
once('infinity::postsoa::scalarOne(postVoiceBank,int(voiceSlot),','infinity::postsoa::scalarOwnedOne(postVoiceBank,0,')
a1=body.index('                if(batchPost){');a2=body.index('                infinity::postsoa::scalarOwnedOne',a1)
body=body[:a1]+body[a2:]
a1=body.index('            if(filterMode>=7){');a2=body.index('            }else if(filterMode==6){',a1)
body=body[:a1]+'            if(filterMode>=7){v.active=false;continue;\n'+body[a2:]
block=s[s.index('void SpaceInfinityProcessor::renderBlock('):a]
helpers=[]
for key in ('advanceLfo','routeDynamic','scanWithRoutes'):
 start=block.index('    const auto '+key+'=[&]');end=block.index('\n    };',start)+len('\n    };')
 helpers.append(block[start:end])
body='\n'.join(helpers)+'\n'+body
# No reachable custom source; remove even the borrowed-media type from step.
once('        const TableRenderState renderTable{};\n','')
once('return shape==30?(cleanVco?renderTable.quality->sample(phase,scan,increment,lodHint):renderTable.table->sample(phase,scan)):oscillatorFrameSample','return oscillatorFrameSample')
a1=body.index('                    if(shape==30){');a2=body.index('else if(shape<30&&position==0.f){',a1)
body=body[:a1]+'                    if(shape<30&&position==0.f){'+body[a2+len('else if(shape<30&&position==0.f){'):]
once('const auto f=shape==30?renderTable.quality->frameRead(scan):physicalWaveBankForPadProbe().frameRead(shape,scan);','const auto f=physicalWaveBankForPadProbe().frameRead(shape,scan);')
a1=body.index('                if(reuseLod&&count>1&&shape==30');a2=body.index('                // Ordinary bandlimited',a1)
body=body[:a1]+body[a2:]
assert 'renderTable.' not in body
# The earlier 4x tile used compile-time false native/compact alternatives.
# Eliminate their dead branches rather than capture pointers or unused arrays.
a1=body.index('                const bool plainEdgeCandidate=');a2=body.index('                const bool sparseEligible=',a1)
body=body[:a1]+'                constexpr float nativeEdgeMix=0.f;\n                constexpr const float* compactFrame=nullptr;\n'+body[a2:]
a1=body.index('                if(compactFrame&&sharedUnison&&count>1){')
a2=body.index('#if defined(__x86_64__) || defined(_M_X64)\n                // Evaluate only at table/warp dispatch.',a1)
body=body[:a1]+body[a2:]
a1=body.index('                if(nativeEdgeMix==1.f&&sharedUnison&&count>1){')
a2=body.index('                if(nativeEdgeMix==0.f&&sharedUnison&&count>1&&shape==0',a1)
body=body[:a1]+body[a2:]
a1=body.index('                    if(nativeRawTriangle&&diagnosticRawTriangleVector')
a2=body.index('                    if(shape==2&&useAvx2Saw',a1)
body=body[:a1]+body[a2:]
body=re.sub(r'nativeRawTriangle\?rawTriangleRamp->sample\([^)]*\):', '',body)
a1=body.index('                        if(nativeRawTriangle)');a2=body.index('                        double qualityRate=',a1)
body=body[:a1]+body[a2:]
a1=body.index('        const float* compactMip=nullptr;');a2=body.index('        const auto& noiseAttacks=',a1)
body=body[:a1]+body[a2:]
assert all(x not in body for x in ('rawTriangleRamp','compactTierHints','edgeInverseRates','renderMedia','sampleVoiceState','characterFilters'))


# No default capture and no explicit processor capture. Plain captures of
# local C arrays copy their full arrays (not pointer-decayed init captures).
# Members copied with explicit value init-captures, never borrowed.
capture='''curves lfoSteps timing lfoMono loopback lfoModes lfoEnabled preparedLfos timeRoutes timeRouteCount
voiceSpecificLfos declick ampScale attack release sustain attackStep legacyAttackStep decayStep releaseFactor releaseFactorSub
sampleLayer sampleFidelity samplePitchMod wave secondWave warpEnvelope1 warpEnvelope2 warp1 warp2 filterKeyTrack
secondary layerA layerB extensionDriftA extensionDriftB warpEnvDepthA warpEnvDepthB warpAmount1 warpAmount2 tune1 tune2
unison1 unison2 sharedUnison newKernels trackKernels manualUnison unisonSettings wtSpread warpSpread voiced
spreadA spreadB blendA blendB pitchVelocity pitchAmount pitchAttack pitchDecay glideSeconds glideStep
bodyProbeA bodyProbeB midProbeA midProbeB stackGeometry unisonTopology topologyFadeLength inverseTopologyFade
noiseType noiseMode noiseAttackType noisePitchRate subRatio subShape cutoffSmoothing subGainSmoothing width1 width2
baseStackWidth stackInverseNorm baseStackWidthGain stackMinWeight stackMaxSpread filterScale filterA filterD filterS filterR
independentWTPos filterAmount scanRoutes scanRouteCounts levelRoutes levelRouteCounts modernExpression filterVelocity ampVelocity
subEnabled subLevel transitionAmount transitionTime transitionExponent transitionReverse filterMode cleanVco stereoFilters
ampHold filterHold concertPitch originalAmpCurves originalFilterCurves ampContour filterContour upgraded timedEnvelope
dcCoefficient driftSlew driftInterval studioFlow matchFilter refined noiseMemoryCoefficient noiseBandwidthGain
soundLife modulation drive lfoDepth groupedLocalLfos groupedLocalControls sparseEligibleBlock localModulation legacyDependencies
localMotionOnly localAttackDependency localCutoffDependency curvedAmpActive staticNoteControls motionIndependentKinetics renderWarp16'''.split()
member='''sr useAvx2Saw signatureCoefficients pinkNoisePoles diagnosticCountLegacyDependencies diagnosticCountLegacyLod
diagnosticGuardedLegacyLod diagnosticPadTables diagnosticCountPadTables'''.split()
captures=', '.join(capture+[f'{n}={n}' for n in member]+['voiceCount=voiceWork.count','lowWeight=lowWeight.foundationRead()'])
decl='''    struct OwnedNote {
        Voice voice{};
        infinity::postsoa::OwnedBank post{};
        infinity::experiments::SparseOscWork<1> sparse{};
        infinity::PreparedNoteKinetics kinetics{};
        uint32_t preparedMask=0;
        infinity::ExactExp2Cache cutoffCohort{};
        std::array<uint64_t,9> tables{};
        std::array<uint64_t,4> legacy{};
        std::array<uint64_t,5> lod{};
        uint64_t kernelFrames=0,kernelTaps=0;
        std::array<NoteTileResult,64> result{};
        bool complete=false;
    };
    const auto makeOwnedStep=[&](){
        return ['''+captures+'''](const NoteTileFrame& context,size_t voiceSlot,OwnedNote& owned,NoteTileResult& result) noexcept {
'''+body+'''        };
    };
    // Copy exact per-slot side banks (only active sparse cache is meaningful).
    // All state in a job is owned, never pointing into this processor.
    const auto initOwned=[&](OwnedNote& d,size_t slot) noexcept {
        d=OwnedNote{};
        d.voice=voices[slot];const auto bit=uint32_t(1)<<slot;
        if(preparedNoteMask&bit){d.preparedMask=bit;d.kinetics=preparedNoteKinetics[slot];}
        d.post.rate=postVoiceBank.rate;d.post.low=postVoiceBank.low;d.post.mid=postVoiceBank.mid;
        d.post.high=postVoiceBank.high;d.post.dc=postVoiceBank.dc;
        for(size_t i=0;i<2;++i){
            const size_t k=slot*2+i;
            d.post.bass[i]=postVoiceBank.bass[k];d.post.mud[i]=postVoiceBank.mud[k];d.post.air[i]=postVoiceBank.air[k];
            d.post.dcIn[i]=postVoiceBank.dcIn[k];d.post.dcOut[i]=postVoiceBank.dcOut[k];d.post.postDc[i]=postVoiceBank.postDc[k];
        }
        d.sparse.isPulse=sparseOscWork.isPulse;
        if(sparseAny)for(size_t o=0;o<2;++o){
            d.sparse.active[o]=(sparseOscWork.active[o]&bit)?1u:0u;
            d.sparse.blocked[o]=(sparseOscWork.blocked[o]&bit)?1u:0u;
            if(d.sparse.active[o]){
                if(d.sparse.isPulse[o])d.sparse.pulse[o][0]=sparseOscWork.pulse[o][slot];
                else d.sparse.saw[o][0]=sparseOscWork.saw[o][slot];
            }
        }
    };
    const auto commitOwned=[&](const OwnedNote& d,size_t slot,int n,auto& results) noexcept {
        const auto generation=voices[slot].age;
        if(!d.complete||!d.voice.active||d.voice.retireRemaining||d.voice.age!=generation)++diagnosticPadNoteTileCounts[5];
        voices[slot]=d.voice;
        const uint32_t bit=uint32_t(1)<<slot;
        if(d.preparedMask&bit){preparedNoteMask|=bit;preparedNoteKinetics[slot]=d.kinetics;}
        else preparedNoteMask&=~bit;
        for(size_t i=0;i<2;++i){
            const size_t k=slot*2+i;
            postVoiceBank.bass[k]=d.post.bass[i];postVoiceBank.mud[k]=d.post.mud[i];postVoiceBank.air[k]=d.post.air[i];
            postVoiceBank.dcIn[k]=d.post.dcIn[i];postVoiceBank.dcOut[k]=d.post.dcOut[i];postVoiceBank.postDc[k]=d.post.postDc[i];
        }
        if(sparseAny)for(size_t o=0;o<2;++o){
            sparseOscWork.active[o]=(sparseOscWork.active[o]&~bit)|(d.sparse.active[o]?bit:0u);
            sparseOscWork.blocked[o]=(sparseOscWork.blocked[o]&~bit)|(d.sparse.blocked[o]?bit:0u);
            if(d.sparse.active[o]){
                if(d.sparse.isPulse[o])sparseOscWork.pulse[o][slot]=d.sparse.pulse[o][0];
                else sparseOscWork.saw[o][slot]=d.sparse.saw[o][0];
            }
        }
        sparseOscWork.rendered+=d.sparse.rendered;
        for(size_t i=0;i<d.tables.size();++i)diagnosticPadTableCounts[i]+=d.tables[i];
        for(size_t i=0;i<d.legacy.size();++i)diagnosticLegacyDependenciesCalls[i]+=d.legacy[i];
        for(size_t i=0;i<d.lod.size();++i)diagnosticLegacyLodCalls[i]+=d.lod[i];
        candidate13StackFrames+=d.kernelFrames;candidate13TapFrames+=d.kernelTaps;
        for(int j=0;j<n;++j){results[size_t(j)][slot]=d.result[size_t(j)];if(!d.result[size_t(j)].written)++diagnosticPadNoteTileCounts[5];}
    };
'''
s=s[:b]+decl+s[b:]
anchor='    constexpr int noteTileCapacity=64;'
assert s.count(anchor)==1
s=s.replace(anchor,anchor+'''
    using OwnedStep=decltype(makeOwnedStep());
    static_assert(std::is_trivially_copyable_v<OwnedStep>);
    static_assert(std::is_trivially_copyable_v<OwnedNote>);
    using TileFrames=std::array<std::optional<NoteTileFrame>,noteTileCapacity>;
    static_assert(std::is_trivially_destructible_v<NoteTileFrame>);
    static_assert(padowned0928::trivialTupleFields<NoteTileFrame>(std::make_index_sequence<std::tuple_size_v<NoteTileFrame>>{}));
    struct OwnedTile {
        const OwnedStep step;
        const TileFrames frames;
        std::array<OwnedNote,24> notes{};
        std::array<size_t,24> indices{};
        int length;
        OwnedTile(const OwnedStep& source,const TileFrames& tape,int n) noexcept:step(source),frames(tape),length(n){}
        void execute(size_t k,const padowned0928::Status* status) noexcept {
            auto& d=notes[k];
            for(int j=0;j<length;++j){
                if(status&&status->load(std::memory_order_acquire)!=padowned0928::running)return;
                step(*frames[size_t(j)],indices[k],d,d.result[size_t(j)]);
            }
            d.complete=true;
        }
    };
''')
a=s.index('            for(size_t k=0;k<voiceWork.count;++k){\n                const size_t slot=voiceWork.indices[k];\n                const auto generation=voices[slot].age;',s.index('if(const int n=noteTileLength(s)'))
b=s.index('            for(int j=0;j<n;++j)finishNoteTileFrame',a)
old=s[a:b]
branch='''            const bool canOwn=diagnosticPadOwned&&wave>=0&&wave<=51&&secondWave>=0&&secondWave<=51&&wave!=30&&secondWave!=30&&filterMode>=0&&filterMode<7;
            if(canOwn){
                const auto step=makeOwnedStep();
                auto* poolSlot=padOwnedPool?padOwnedPool->acquire():nullptr;
                if(poolSlot){
                    auto& tile=poolSlot->construct<OwnedTile>(step,frames,n);
                    for(size_t k=0;k<voiceWork.count;++k){tile.indices[k]=voiceWork.indices[k];initOwned(tile.notes[k],tile.indices[k]);}
                    poolSlot->publish(voiceWork.count);
                    for(size_t k=0;k<voiceWork.count;++k)if(poolSlot->claim(k)){
                        tile.execute(k,nullptr);poolSlot->finish(k);
                        ++padOwnedCounts[3];
                    }
                    for(size_t k=0;k<voiceWork.count;++k){
                        const size_t slot=tile.indices[k];
                        if(poolSlot->completeOrCancel(k)){
                            commitOwned(tile.notes[k],slot,n,results);
                            ++padOwnedCounts[4];
                        }else{
                            OwnedNote duplicate;initOwned(duplicate,slot);
                            for(int j=0;j<n;++j)step(*frames[size_t(j)],slot,duplicate,duplicate.result[size_t(j)]);
                            duplicate.complete=true;
                            commitOwned(duplicate,slot,n,results);
                            ++padOwnedCounts[5];
                        }
                    }
                }else{
                    if(padOwnedPool)++padOwnedCounts[6];
                    for(size_t k=0;k<voiceWork.count;++k){
                        const size_t slot=voiceWork.indices[k];OwnedNote d;initOwned(d,slot);
                        for(int j=0;j<n;++j)step(*frames[size_t(j)],slot,d,d.result[size_t(j)]);
                        d.complete=true;commitOwned(d,slot,n,results);
                    }
                }
                ++padOwnedCounts[0];padOwnedCounts[1]+=uint64_t(n)*voiceWork.count;
                if(voiceWork.count==24&&released==16)padOwnedCounts[2]+=uint64_t(n);
            }else{
                if(diagnosticPadOwned)++padOwnedCounts[7];
'''+old+'''            }
'''
s=s[:a]+branch+s[b:]
p.write_text(s)
# Native harness mode15 baseline, mode31 owned serial, mode63 owned workers.
replace('Tests/PadStackQuick0928.h','    if(mode<0||mode>15)throw std::runtime_error("pad mode");','    if(mode!=15&&mode!=31&&mode!=63)throw std::runtime_error("pad owned mode");')
replace('Tests/PadStackQuick0928.h','        p->usePadNoteTilesForTesting((mode&8)!=0);','''        p->usePadNoteTilesForTesting((mode&8)!=0);
        p->usePadOwnedForTesting((mode&16)!=0,(mode&32)!=0,[](void(*fn)(void*) noexcept,void* data,uint64_t* result) noexcept{
            rtalloc::Counts count;{rtalloc::Scope scope(count);fn(data);}
            result[0]=count.allocations;result[1]=count.bytes;result[2]=count.deallocations;
        });''')
replace('Tests/PadStackQuick0928.h','wave_a,wave_b,clean,','wave_a,wave_b,filter_selection,clean,')
replace('Tests/PadStackQuick0928.h',"<<shapeB<<','<<get(\"cleanVCO\")","<<shapeB<<','<<p->filterSelection()<<','<<get(\"cleanVCO\")")
replace('Tests/PadStackQuick0928.h','tile_invariant_failures\\n','tile_invariant_failures,owned_tiles,owned_note_samples,owned_full_frames,caller_claimed,accepted,duplicates,pool_exhausted,unsupported_tiles,worker_done,worker_cancelled,worker_new,worker_bytes,worker_delete,process_cpu_ms,caller_cpu_ms,worker_threads\\n')
replace('Tests/PadStackQuick0928.h','#include <vector>','#include <vector>\n#if defined(_WIN32)\n#ifndef NOMINMAX\n#define NOMINMAX\n#endif\n#include <windows.h>\n#endif')
replace('Tests/PadStackQuick0928.h','        for(int i=0;i<blocks;++i){','''        const auto cpuTimes=[](){
#if defined(_WIN32)
            FILETIME c{},e{},k{},u{};
            const auto add=[](FILETIME a,FILETIME b){ULARGE_INTEGER aa{},bb{};aa.LowPart=a.dwLowDateTime;aa.HighPart=a.dwHighDateTime;bb.LowPart=b.dwLowDateTime;bb.HighPart=b.dwHighDateTime;return double(aa.QuadPart+bb.QuadPart)*.0001;};
            if(!GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u))throw std::runtime_error("process CPU query");
            const auto process=add(k,u);
            if(!GetThreadTimes(GetCurrentThread(),&c,&e,&k,&u))throw std::runtime_error("thread CPU query");
            return std::array<double,2>{process,add(k,u)};
#else
            return std::array<double,2>{-1.,-1.};
#endif
        };
        const auto cpuStart=cpuTimes();
        for(int i=0;i<blocks;++i){''')
replace('Tests/PadStackQuick0928.h','        writer.reset();','''        p->finishPadOwnedForTesting(); // outside callback; join speculative workers before CPU accounting
        const auto cpuEnd=cpuTimes();
        writer.reset();''')
replace('Tests/PadStackQuick0928.h',"for(auto x:p->padNoteTileCountsForTesting())sum<<','<<x;sum<<'\\n';",
'''for(auto x:p->padNoteTileCountsForTesting())sum<<','<<x;
        for(auto x:p->padOwnedCountsForTesting())sum<<','<<x;for(auto x:p->padWorkerCountsForTesting())sum<<','<<x;
        sum<<','<<cpuEnd[0]-cpuStart[0]<<','<<cpuEnd[1]-cpuStart[1]<<','<<p->padWorkerThreadsForTesting()<<'\\n';''')
print('Actual owned note tile and nonblocking worker candidate injected; native compile/parity/timing gates still required')
