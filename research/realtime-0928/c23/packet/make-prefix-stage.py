from pathlib import Path
import difflib
orig=Path('../../candidate22/packet/PluginProcessor.note-draft.cpp').read_text()
s=orig
start=s.index('            const auto driftRatios=driftControls.ratios')
end=s.index('            const auto stack=[&]',start)
prefix=s[start:end]
readwave=prefix[prefix.index('            const auto readWave='):prefix.index('            const float scanA=')]
warp=prefix[prefix.index('            const auto readWarp='):prefix.index('            float subModulator=')]
# The frame-level function still captures exactly the same immutable state.
readForDrift=readwave.replace('const auto readWave=[&](double phase','const auto readWaveForDrift=[&](const std::array<float,2>& drift,double phase')
wrapper='''            const auto readWave=[&](double phase,int shape,float scan,double increment=0,bool force=false,float lodHint=-1){
                return readWaveForDrift(drift,phase,shape,scan,increment,force,lodHint);
            };
'''
prefix=prefix.replace(readwave,wrapper).replace(warp,'')
aliases=['voiceLfoValues','movingModulation','voiceSubLevel','voiceSignature','baseGain1','baseGain2','voiceGain1','voiceGain2','drift','pitchOffset']
helper='''        // Exact source prefix: advances note-local pitch, sub and foundation
        // once; rawSub/foundation retain the current source's semantics.
        struct SynthPrefix {double freq,driftA,driftB;float scanA,scanB,sourceA,sourceB;};
'''+readForDrift.replace('            const auto','        const auto',1)+'''        const auto prepareSynthPrefix=[&](Voice& v,const NoteSetup& setup,float& rawSub,float& foundation){
'''+''.join('            const auto& '+a+'=setup.'+a+';\n' for a in aliases)+prefix+'''            return SynthPrefix{freq,driftA,driftB,scanA,scanB,sourceA,sourceB};
        };
'''
replacement='''            const auto synth=prepareSynthPrefix(v,setup,rawSub,foundation);
            const auto [freq,driftA,driftB,scanA,scanB,sourceA,sourceB]=synth;
'''+wrapper+warp
s=s[:start]+replacement+s[end:]
anchor='        for(size_t workSlot=0;workSlot<voiceWork.count;)'
assert s.count(anchor)==1
s=s.replace(anchor,helper+anchor)
Path('PluginProcessor.prefix-draft.cpp').write_text(s)
Path('prefix-stage-draft.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
