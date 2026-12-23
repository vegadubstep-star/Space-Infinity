from pathlib import Path
import difflib
p=Path('PluginProcessor.continuation-draft.cpp')
a=p.read_text()
s=a
start=s.index('        lfoPhase+=lfoRate/sr;')
end=s.index('#if defined(__x86_64__) || defined(_M_X64)\n        const infinity::postsoa::Controls postControls',start)
stage=s[start:end]
# Local notes/accumulators must stay frame-local until replay. Extract them
# from the otherwise audio-independent control capture block.
locals_=[
'        std::array<float,28> voiceModulation; // initialized only for voice-local routes\n',
'        infinity::LfoFrameMemo lfoMemo;\n',
'        infinity::SharedVoiceControls localControls;\n',
'        bool localControlsValid=false;\n',
'        double filterInputPower=0,filterOutputPower=0;\n',
'        infinity::FilterFrameMemo filterCoefficientMemo;\n',
]
for line in locals_:
    assert stage.count(line)==1
    stage=stage.replace(line,'')
assert stage.count('        float out=0, side=0;const float lfo=')==1
stage=stage.replace('        float out=0, side=0;const float lfo=','        const float lfo=')
panline=next(l for l in stage.splitlines(True) if 'const auto panSignal=' in l)
stage=stage.replace(panline,'')
# Explicit value capture: no references to the temporary frame or local
# lfo arrays. C++17 tuple uses exact deduced member types. Derived scalar
# aliases are reconstructed by value in the note/replay context.
names='lfoValues sharedMovingModulation preFilterDrive lfo board driftControls signatureOnlyDrift bendRatio fc weight shareControls controlInputs common shareCutoff commonCutoff memoFilterCoefficients sharedScan commonScanA commonScanB sharedSub commonSub sharedNoise commonNoise'.split()
bind=', '.join(names)
stage+='        return std::tuple{'+bind+'};\n'
wrapper='''    // Extract only post-MIDI control preparation. Existing single-frame
    // invocation is deliberately unchanged; future bounded tiles may use
    // this only when the global coefficient mutation and work-count
    // dependencies satisfy the stricter temporal eligibility contract.
    const auto captureRenderFrame=[&](int s,const infinity::RenderScalarFrame& scalar){
        const float smoothedDetune=scalar.detune;
'''+stage+'''    };
'''
# remove local aliases that are no longer referenced by capture itself,
# but keep all expressions/side effects at their original logical time.
pre=s.index('    for(int s=0;s<b.getNumSamples();++s){',s.index('uint32_t preparedNoteMask=0;'))
replacement='        const auto frameValues=captureRenderFrame(s,scalar);\n'+''.join(f'        const auto& {name}=std::get<{i}>(frameValues);\n' for i,name in enumerate(names))
replacement+='        float out=0,side=0;\n'+''.join(locals_)+panline
replacement+='''        const auto& live=scalar.live;const auto& scanned=scalar.scanned;
        const float character=scalar.character,labLevel=scalar.labLevel;
        const float signatureStrength=scalar.signature,density=scalar.density;
        const auto& detail=scalar.detail;const auto& pan=scalar.pan;
        const float voiceStereo=scalar.stereo,voltageBlend=scalar.voltageBlend;
        const float wanderScale=scalar.wanderScale,thermalScale=scalar.thermalScale,voicePitchScale=scalar.voicePitchScale,
            filterSpreadScale=scalar.filterSpreadScale,voiceLevelScale=scalar.voiceLevelScale,pulseDriftScale=scalar.pulseDriftScale;
        const float commonTiming=scalar.commonTiming;
        const float circuitDrive=scalar.circuitDrive,warmthDrive=scalar.warmthDrive,warmthBias=scalar.warmthBias;
        const float circuitResonance=scalar.resonance;
        const double fineSampleRatio=scalar.fineSampleRatio;
'''
s=s[:start]+replacement+s[end:]
s=s[:pre]+wrapper+s[pre:]
# explicitly include tuple, independent of other transitive includes
s=s.replace('#include "NoteContinuation22.h"','#include "NoteContinuation22.h"\n#include <tuple>',1)
Path('frame-stage-draft.patch').write_text(''.join(difflib.unified_diff(a.splitlines(True),s.splitlines(True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
Path('PluginProcessor.frame-draft.cpp').write_text(s)
