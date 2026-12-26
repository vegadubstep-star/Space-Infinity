"""CI-only source/dataflow refactor and exact 4x prefilter+main filter bank.
Apply after the existing pad table research injection. No paid workflow.
Not intended to ship until actual whole-callback/parity/lifecycle gates."""
from pathlib import Path
root=Path('native-vst3')
def replace(p,a,b):
    p=root/p;s=p.read_text();assert s.count(a)==1,(p,a,s.count(a));p.write_text(s.replace(a,b))
replace('Source/PluginProcessor.h','    bool diagnosticPadTables=false,diagnosticCountPadTables=false;',
        '    bool diagnosticPadTables=false,diagnosticCountPadTables=false;\n    bool diagnosticPadFrameBank=false;\n    uint64_t diagnosticPadFrameGroups=0;')
replace('Source/PluginProcessor.h','    void usePadTablesForTesting(bool enabled,bool count=false) noexcept {',
        '    void usePadFrameBankForTesting(bool enabled) noexcept {diagnosticPadFrameBank=enabled;diagnosticPadFrameGroups=0;}\n    uint64_t padFrameGroupsForTesting() const noexcept {return diagnosticPadFrameGroups;}\n    void usePadTablesForTesting(bool enabled,bool count=false) noexcept {')
p=root/'Source/PluginProcessor.cpp';s=p.read_text()
s='#include "PadFrameBank0928.h"\n'+s
anchor='    for(int s=0;s<b.getNumSamples();++s){'
pos=s.index(anchor,s.index('void SpaceInfinityProcessor::renderBlock('))
s=s[:pos]+'''#if defined(__x86_64__) || defined(_M_X64)
    // Bank owns per-note states only within this renderBlock. Any unqualified
    // path restores the exact original Voice fields. New age means noteOn
    // reset the slot, never restore old state into a new generation.
    padframe0928::Bank padFrameBank;
#endif
'''+s[pos:]
a=s.index('            if(voiceSignature>0)v.signature.preFilter(raw,rawSide')
b=s.index('            if(voiceSignature>0)v.signature.resonanceBody(',a)
c=s.index('            finishVoice(v,voiceL,voiceR);sumVoice(voiceSlot,v.lastL,v.lastR);',b)+len('            finishVoice(v,voiceL,voiceR);sumVoice(voiceSlot,v.lastL,v.lastR);')
early=s[a:b].replace('            float filtered;\n            float filteredSide=0.0f;\n','')
late=s[b:c].replace('movingModulation[5]','packet.movingDrive').replace('postFrame.mask|=uint32_t(1)<<voiceSlot;continue;','postFrame.mask|=uint32_t(1)<<voiceSlot;return;')
early=early.replace('movingModulation[10]','packet.movingResonance')
assert 'movingModulation[' not in early+late
front='''        std::array<padframe0928::Packet,padframe0928::notes> framePackets;
        uint32_t padFrameMask=0;
        const auto consumePadPacket=[&](padframe0928::Packet& packet,bool prepared){
            const auto voiceSlot=packet.slot;auto& v=voices[voiceSlot];
            float raw=packet.raw,rawSide=packet.rawSide;
            const float rawSub=packet.rawSub,bypass=packet.bypass,bypassSide=packet.bypassSide,foundation=packet.foundation;
            const float voiceSignature=packet.voiceSignature,voiceFc=packet.voiceFc,voiceOnePole=packet.voiceOnePole,voiceRes=packet.voiceRes;
            const double voiceG=packet.voiceG;
            const float voiceGain1=packet.voiceGain1,voiceGain2=packet.voiceGain2,voiceSubLevel=packet.voiceSubLevel,voiceNoise=packet.voiceNoise;
            float filtered=packet.filtered,filteredSide=packet.filteredSide;
            if(!prepared){
#if defined(__x86_64__) || defined(_M_X64)
                padFrameBank.release(voiceSlot,v);
#endif
'''+early+'''            }
'''+late+'''
        };
'''
# Replace original note tail with packet. Scalar mode retains same occurrence and order.
call='''#if defined(__x86_64__) || defined(_M_X64)
            if(diagnosticPadFrameBank&&batchPost&&v.source==0&&voiceSignature>0.f&&
               stereoFilters&&refined&&filterMode>=0&&filterMode<=4){
                padframe0928::Packet packet{voiceSlot,raw,rawSide,rawSub,bypass,bypassSide,foundation,
                    voiceSignature,voiceFc,voiceOnePole,voiceRes,voiceG,
                    movingModulation[5],movingModulation[10],voiceGain1,voiceGain2,voiceSubLevel,voiceNoise};
                if(filterMode>0){
                    v.svf.prepare(voiceG,1.4142f-voiceRes*1.34f);if(filterMode==4)v.svfCascade.prepare(voiceG,1.4142f);
                    packet.filterG=v.svf.g;packet.inv=v.svf.reciprocal;packet.inv2=v.svfCascade.reciprocal;packet.damping=v.svf.damping;
                }
                framePackets[voiceSlot]=packet;padFrameMask|=uint32_t(1)<<voiceSlot;continue;
            }
#endif
#if defined(__x86_64__) || defined(_M_X64)
            if(diagnosticPadFrameBank)padFrameBank.release(voiceSlot,v);
#endif
'''+s[a:c]
s=s[:a]+call+s[c:]
pos=s.index('        for(size_t workSlot=0;workSlot<voiceWork.count;){',s.index('const auto finishVoice='))
s=s[:pos]+front+s[pos:]
anchor='''#if defined(__x86_64__) || defined(_M_X64)
        if(batchPost){
            // Deferred stage touches independent per-note histories only.'''
assert s.count(anchor)==1
s=s.replace(anchor,'''#if defined(__x86_64__) || defined(_M_X64)
        if(padFrameMask){
            // Complete 8-slot groups own independent histories and use the
            // exact frame controls. Noncontiguous or partial groups take the
            // original scalar continuation, in ascending slot order.
            for(size_t base=0;base<padframe0928::notes;base+=8){
                const uint32_t mask=uint32_t(255)<<base;
                const bool full=(padFrameMask&mask)==mask;
                if(full){
                    for(size_t k=base;k<base+8;++k)padFrameBank.acquire(k,voices[k]);
                    padframe0928::runEight(padFrameBank,framePackets.data(),base,filterMode,signatureCoefficients,inputColour,{character,warmthDrive,warmthBias,warmthCentre,warmthScale},preFilterDrive>0);
                    if(diagnosticCountPadTables)++diagnosticPadFrameGroups;
                }
                for(size_t k=base;k<base+8;++k)if(padFrameMask&(uint32_t(1)<<k))consumePadPacket(framePackets[k],full);
            }
        }
        if(batchPost){
            // Deferred stage touches independent per-note histories only.''')
anchor='    for(size_t lfo=0;lfo<3;++lfo)if(lfoEnabled[lfo])displayedLfoPhase[lfo].store(timing[lfo].position(designerPhase[lfo]),std::memory_order_relaxed);'
assert s.count(anchor)==1
s=s.replace(anchor,'''#if defined(__x86_64__) || defined(_M_X64)
    for(size_t k=0;k<padframe0928::notes;++k)padFrameBank.release(k,voices[k]);
#endif
'''+anchor)
p.write_text(s)
# Existing dedicated AVX2 translation unit build settings, compiler fallback
# not selected on an unsupported processor.
p=root/'CMakeLists.txt';s=p.read_text()
a='Source/PostVoiceSoAAvx2.cpp Source/PositiveSaw.cpp'
assert s.count(a)==3
s=s.replace(a,'Source/PostVoiceSoAAvx2.cpp Source/PadFrameBank0928.cpp Source/PositiveSaw.cpp');p.write_text(s)
print('Applied actual source/dataflow boundary and exact frame bank (not compiled in JUCE yet)')

replace('Tests/PadStackQuick0928.h','    if(mode<0||mode>3)throw std::runtime_error("pad mode");','    if(mode<0||mode>7)throw std::runtime_error("pad mode");')
replace('Tests/PadStackQuick0928.h','        p->usePadTablesForTesting(tables,count);','        p->usePadTablesForTesting(tables,count);\n        p->usePadFrameBankForTesting((mode&4)!=0);')
replace('Tests/PadStackQuick0928.h','legacy_raw,legacy_custom,legacy_band\\n','legacy_raw,legacy_custom,legacy_band,frame_groups\\n')
replace('Tests/PadStackQuick0928.h',"for(auto x:routes)sum<<','<<x;sum<<'\\n';","for(auto x:routes)sum<<','<<x;sum<<','<<p->padFrameGroupsForTesting()<<'\\n';")
