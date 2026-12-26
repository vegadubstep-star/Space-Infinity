"""CI-only actual 4x serial note-major tile. Requires the exact pad frame injection.
No threads, extra latency, rate changes, allocations, tail cuts or production flags.
The original frame-major body stays selectable and is the fallback at MIDI or
when a strict independent-note/lifecycle guard cannot prove the tile.
"""
from pathlib import Path
root=Path('native-vst3')
def replace(p,a,b):
    p=root/p;s=p.read_text();assert s.count(a)==1,(p,a,s.count(a));p.write_text(s.replace(a,b))
replace('Source/PluginProcessor.h','    bool diagnosticPadFrameBank=false;',
'''    bool diagnosticPadFrameBank=false,diagnosticPadNoteTiles=false;
    std::array<uint64_t,6> diagnosticPadNoteTileCounts{};''')
replace('Source/PluginProcessor.h','    void usePadFrameBankForTesting(bool enabled) noexcept {',
'''    void usePadNoteTilesForTesting(bool enabled) noexcept {diagnosticPadNoteTiles=enabled;diagnosticPadNoteTileCounts={};}
    auto padNoteTileCountsForTesting() const noexcept {return diagnosticPadNoteTileCounts;}
    void usePadFrameBankForTesting(bool enabled) noexcept {''')

p=root/'Source/PluginProcessor.cpp';s=p.read_text()
s='#include <tuple>\n#include <optional>\n'+s
start=s.index('void SpaceInfinityProcessor::renderBlock(')
loop='    for(int s=0;s<b.getNumSamples();++s){\n'
a=s.index(loop,start)+len(loop)
prepEnd=s.index('#if defined(__x86_64__) || defined(_M_X64)\n        const infinity::postsoa::Controls postControls',a)
prep=s[a:prepEnd]
# MIDI remains solely in the original loop. A tile stops strictly before next
# event; pressure work is disabled by the eligibility predicate.
m=prep.index('        const bool midiDue=')
n=prep.index('        lfoPhase+=',m)
prep=prep[:m]+prep[n:]
# Per-note-local state is constructed inside the note step, not on the tape.
for line in ('        std::array<float,28> voiceModulation; // initialized only for voice-local routes\n',
             '        infinity::LfoFrameMemo lfoMemo;\n',
             '        infinity::SharedVoiceControls localControls;\n',
             '        bool localControlsValid=false;\n'):
    assert prep.count(line)==1
    prep=prep.replace(line,'')
# Define concrete explicit value snapshots. Every referenced mutable per-frame
# control or precomputed coefficient belongs to this tuple; no pointer to
# scalarFrame internals, temporary locals, ramp rows, or frame buffers.
fields='scalar smoothedDetune melt airCoefficient airMix pinkMix freeWhite freeNoise lfoValues sharedMovingModulation preFilterDrive lfo live scanned character labLevel signatureStrength density detail pan board voiceStereo range voltageBlend wanderScale thermalScale voicePitchScale filterSpreadScale voiceLevelScale pulseDriftScale driftControls signatureOnlyDrift commonTiming circuitDrive warmthDrive warmthBias warmthCentre warmthScale bendRatio circuitCutoff circuitResonance fc weight fineSampleRatio shareControls controlInputs common shareCutoff commonCutoff sharedScan commonScanA commonScanB sharedSub commonSub sharedNoise commonNoise sourcePanGains inputColour legacyInputGain legacyInputNormalisation signatureAmpCurves signatureFilterCurves colour voltageColour tileRamps'.split()
bindings='\n'.join('        const auto& '+name+'=std::get<'+str(i)+'>(context);' for i,name in enumerate(fields[:-1]+['unisonRateRamps']))
capture=', '.join(fields)
# Only 16 actual taps are eligible. Copy all chronological ratios/logs used by
# the qualified route and its conservative full-ramp bound, not the 128-tap
# target/step arrays that are never consumed by the note. Advance original
# canonical ramps exactly once per internal sample during prep.
prepare='''
#if defined(__x86_64__) || defined(_M_X64)
    struct TileRampRead {
        alignas(32) std::array<double,16> rates{},logarithms{};
        double limit=0;
        double topMipRateLimit() const noexcept {return limit;}
    };
    const auto prepareNoteTileFrame=[&](int s){
'''+prep+'''
        std::array<TileRampRead,2> tileRamps;
        for(size_t osc=0;osc<2;++osc){
            std::copy_n(unisonRateRamps[osc].rates.data(),16,tileRamps[osc].rates.data());
            std::copy_n(unisonRateRamps[osc].logarithms.data(),16,tileRamps[osc].logarithms.data());
            tileRamps[osc].limit=unisonRateRamps[osc].topMipRateLimit();
        }
        return std::make_tuple('''+capture+''');
    };
    using NoteTileFrame=decltype(prepareNoteTileFrame(0));
    struct NoteTileResult {
        float l=0,r=0,cutoff=0,resonance=0;
        double inputPower=0,outputPower=0;
        bool written=false;
    };
'''
# Preserve exact original finish and complete note pipeline; skip the
# cross-note vector-stage staging in the tile, use its already existing exact
# scalar continuation per note. Original bank state is committed before tile.
finishStart=s.index('        const auto finishVoice=',prepEnd)
finishEnd=s.index('        std::array<padframe0928::Packet',finishStart)
finish=s[finishStart:finishEnd]
noteStart=s.index('            if(localModulation&&!voiceSpecificLfos)voiceModulation=',finishEnd)
noteEnd=s.index('\n        }\n#if defined(__x86_64__) || defined(_M_X64)\n        if(padFrameMask)',noteStart)
note=s[noteStart:noteEnd]
# Remove only QA injected frame-bank dispatch; keep the original scalar
# prefilter/circuit and all signal and state updates.
d=note.index('#if defined(__x86_64__) || defined(_M_X64)\n            if(diagnosticPadFrameBank&&batchPost')
e=note.index('            if(voiceSignature>0)v.signature.preFilter',d)
note=note[:d]+note[e:]
# Guarded synth route. Constant-propagate disjoint sample-only cases and
# native/compact quality alternatives out of this exact full-rate renderer.
# No write to v.source exists inside the extracted original pipeline.
import re
assert not re.search(r'v\.source\s*=(?!=)',note)
note=note.replace('v.source','tileVoiceSource')
# Remove unreachable native/compact quality routes by making their dispatch
# predicates constant on the verified 4x/no compact route.
note=note.replace('const bool plainEdgeCandidate=nativeEdgeQuality','const bool plainEdgeCandidate=tileNativeEdgeQuality')
note=note.replace('const bool nativeRawTriangle=rawTriangleRamp&&','const bool nativeRawTriangle=tileNativeEdgeQuality&&rawTriangleRamp&&')
note=note.replace('const int compactFamily=compactMip?', 'const int compactFamily=tileCompactMip?')
note=note.replace('const float* compactFrame=compactMip&&', 'const float* compactFrame=tileCompactMip&&')
# Use the exact original code for each note and frame. Fresh memo means an
# independent note evaluates its own LFO (the original memo only restores
# identical inputs/state). Original ordered accumulation occurs after all
# notes are computed. No output-clock state is advanced by the note.
render='''
    const auto noteTileStep=[&](const NoteTileFrame& context,size_t voiceSlot,NoteTileResult& result){
'''+bindings+'''
        const auto& unisonRates1=unisonRateRamps[0].rates;
        const auto& unisonRates2=unisonRateRamps[1].rates;
        constexpr int tileVoiceSource=0;
        constexpr bool tileNativeEdgeQuality=false,tileCompactMip=false,batchPost=false;
        const auto panSignal=[](float& mid,float& side,float position){if(position==0)return;const float angle=(position+1)*juce::MathConstants<float>::pi*.25f;const float l=(mid+side)*(position>=1?0:std::cos(angle)*1.41421356237f),r=(mid-side)*(position<=-1?0:std::sin(angle)*1.41421356237f);mid=(l+r)*.5f;side=(l-r)*.5f;};
        const infinity::postsoa::Controls postControls(signatureStrength,density);
        std::array<float,28> voiceModulation;
        infinity::LfoFrameMemo lfoMemo;
        infinity::SharedVoiceControls localControls;
        bool localControlsValid=false;
        auto& v=voices[voiceSlot];
        auto& filterInputPower=result.inputPower;auto& filterOutputPower=result.outputPower;
        auto& visualCutoff=result.cutoff;auto& visualResonance=result.resonance;
        const auto sumVoice=[&](size_t slot,float l,float r){(void)slot;result.l=l;result.r=r;result.written=true;};
'''+finish+'''
        // The do/while retains the original loop's early-continue semantics.
        // None of those retirement/sample paths can be reached under the
        // tile predicate; the explicit invariant counter catches violations.
        do {
'''+note+'''
        } while(false);
    };
'''
endStart=s.index('        const float matched=studioFlow?filterLevelMatch.process',noteEnd)
endEnd=s.index('\n    }\n#if defined(__x86_64__) || defined(_M_X64)\n    for(size_t k=0;k<padframe0928::notes;',endStart)
output=s[endStart:endEnd]
# Gate before any shared controls or canonical voices are modified. For a
# released note MusicalTail has a monotonically decreasing remaining time;
# each recomputed release step <= 1/(.0015*sr) (original sub/declick minimum).
# Bound includes current cached step and FP safety margin; otherwise original
# sample-major code handles every frame, including retirement in exact order.
helper='''
    constexpr int noteTileCapacity=64;
    const auto noteTileLength=[&](int s){
        if(!diagnosticPadNoteTiles||renderOversampling!=4||!useAvx2Saw||!sharedUnison||
           source!=0||voiceMode!=0||limitReleaseWork||!declick||compactMip||nativeEdgeQuality||
           stackGeometry[0].total!=16||stackGeometry[1].total!=16||voiceWork.count<4||
           !std::isfinite(sr)||sr<=0.)return 0;
        const int end=msg==inputMidi.end()?b.getNumSamples():std::min(b.getNumSamples(),(*msg).samplePosition);
        const int len=std::min(noteTileCapacity,end-s);
        if(len<4)return 0;
        for(size_t k=0;k<voiceWork.count;++k){
            const auto& v=voices[voiceWork.indices[k]];
            if(!v.active||v.source!=0||v.retireRemaining>0||v.pressureFade>0)return 0;
            if(v.released){
                const auto& t=v.musicalTail;
                if(!t.active||!std::isfinite(t.remaining)||!std::isfinite(t.step)||!std::isfinite(t.start)||
                   !std::isfinite(t.curve)||t.step<0.||t.remaining<0.||t.remaining>1.||
                   t.curve<.15f||t.curve>.90f||t.start<=0.f)return 0;
                const double step=std::max(t.step,1./std::max(1.,double(.0015f)*sr));
                const double remaining=t.remaining-double(len)*step-1.e-9;
                // Lower bound ignores the positive cubic part of the envelope.
                if(remaining<=0.||double(t.start)*remaining*remaining*(1.-double(t.curve))<=.00031)return 0;
            }
        }
        return len;
    };
    const auto finishNoteTileFrame=[&](int s,const NoteTileFrame& context,const std::array<NoteTileResult,24>& results){
'''+bindings+'''
        float out=0.f,side=0.f;
        double filterInputPower=0.,filterOutputPower=0.;
        for(size_t k=0;k<voiceWork.count;++k){
            const auto& r=results[voiceWork.indices[k]];
            out+=(r.l+r.r)*.5f;side+=(r.l-r.r)*.5f;
            filterInputPower+=r.inputPower;filterOutputPower+=r.outputPower;
            visualCutoff=r.cutoff;visualResonance=r.resonance;
        }
'''+output+'''
    };
#endif
'''
# Actual serial note-major execution on guarded segments. No deferred worker
# can reference these stack-local objects. Ordered mix and global effects
# consume only after every note has reached the identical internal frame.
branch='''
#if defined(__x86_64__) || defined(_M_X64)
        if(const int n=noteTileLength(s);n>0){
            for(size_t k=0;k<padframe0928::notes;++k)padFrameBank.release(k,voices[k]);
            std::array<std::optional<NoteTileFrame>,noteTileCapacity> frames;
            std::array<std::array<NoteTileResult,24>,noteTileCapacity> results{};
            size_t released=0;
            for(size_t k=0;k<voiceWork.count;++k)released+=voices[voiceWork.indices[k]].released;
            for(int j=0;j<n;++j)frames[size_t(j)].emplace(prepareNoteTileFrame(s+j));
            for(size_t k=0;k<voiceWork.count;++k){
                const size_t slot=voiceWork.indices[k];
                const auto generation=voices[slot].age;
                for(int j=0;j<n;++j){
                    auto& r=results[size_t(j)][slot];
                    noteTileStep(*frames[size_t(j)],slot,r);
                    if(!r.written||!voices[slot].active||voices[slot].retireRemaining||voices[slot].age!=generation)
                        ++diagnosticPadNoteTileCounts[5];
                }
            }
            for(int j=0;j<n;++j)finishNoteTileFrame(s+j,*frames[size_t(j)],results[size_t(j)]);
            if(diagnosticCountPadTables){
                ++diagnosticPadNoteTileCounts[0];diagnosticPadNoteTileCounts[1]+=uint64_t(n);
                diagnosticPadNoteTileCounts[2]+=uint64_t(n)*voiceWork.count;
                if(voiceWork.count==24&&released==16)diagnosticPadNoteTileCounts[3]+=uint64_t(n);
            }
            s+=n-1;continue;
        }
        if(diagnosticPadNoteTiles&&diagnosticCountPadTables)++diagnosticPadNoteTileCounts[4];
#endif
'''
s=s[:a-len(loop)]+prepare+render+helper+loop+branch+s[a:]
p.write_text(s)
replace('Tests/PadStackQuick0928.h','    if(mode<0||mode>7)throw std::runtime_error("pad mode");','    if(mode<0||mode>15)throw std::runtime_error("pad mode");')
replace('Tests/PadStackQuick0928.h','        p->usePadFrameBankForTesting((mode&4)!=0);','        p->usePadFrameBankForTesting((mode&4)!=0);\n        p->usePadNoteTilesForTesting((mode&8)!=0);')
replace('Tests/PadStackQuick0928.h','legacy_band,frame_groups\\n','legacy_band,frame_groups,note_tiles,tile_frames,tile_note_samples,tile_full_frames,tile_fallback_frames,tile_invariant_failures\\n')
replace('Tests/PadStackQuick0928.h',"sum<<','<<p->padFrameGroupsForTesting()<<'\\n';","sum<<','<<p->padFrameGroupsForTesting();for(auto x:p->padNoteTileCountsForTesting())sum<<','<<x;sum<<'\\n';")
print('Actual processor serial independent-note tile injected. Compile, exact PCM, guard/lifecycle and native callback tests still required.')
