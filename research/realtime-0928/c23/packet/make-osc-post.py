from pathlib import Path
import difflib
orig=Path('PluginProcessor.prefix-draft.cpp').read_text()
s=orig
s=s.replace('#include "NoteContinuation22.h"','#include "NoteContinuation22.h"\n#include "OscPost23.h"')
start=s.index('#if defined(__x86_64__) || defined(_M_X64)\n        // Note-local continuation.')
end=s.index('        // No nonlinear input stages',start)
old=s[start:end]
# Convenience wrappers keep both architectures and current packet dispatch on
# the same exact implementation; no extra DSP or changed controls.
new='''        const std::array<infinity::tile23::OscPostControls,2> oscillatorPostControls{{
            {stackGeometry[0].total,unisonTopology[0],topologyFadeLength,inverseTopologyFade,bodyProbeA,midProbeA,live[5],tune1},
            {stackGeometry[1].total,unisonTopology[1],topologyFadeLength,inverseTopologyFade,bodyProbeB,midProbeB,live[6],tune2}
        }};
        const auto finishOscA=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeA,float beforeSideA,float voiceSignature,
                                  float voiceGain1,float voiceWidth1,double freq){
            infinity::tile23::finishA(v,raw,rawSide,bypass,bypassSide,beforeA,beforeSideA,voiceSignature,
                voiceGain1,voiceWidth1,freq,infinity::renderdispatch::sourceOf<SynthOnly>(v)==0,
                oscillatorPostControls[0],sourcePanGains[0],signatureCoefficients);
        };
        const auto finishOscB=[&](Voice& v,float& raw,float& rawSide,float& bypass,float& bypassSide,
                                  float beforeB,float beforeSideB,float voiceSignature,
                                  float voiceGain2,float voiceWidth2,double freq){
            infinity::tile23::finishB(v,raw,rawSide,bypass,bypassSide,beforeB,beforeSideB,voiceSignature,
                voiceGain2,voiceWidth2,freq,oscillatorPostControls[1],sourcePanGains[1],signatureCoefficients);
        };
#if defined(__x86_64__) || defined(_M_X64)
        using NotePostData=infinity::tile22::NoteContinuation;
'''
s=s[:start]+new+s[end:]
# Non-x86 duplicate exact source body.
i=s.index('#else\n            const float beforeA=raw,beforeSideA=rawSide;',s.index('            if(packetTableFrame'))
a=s.index('            if(voiceSignature>0&&voiceGain1>1.e-8f){',i)
b=s.index('            const float beforeB=',a)
s=s[:a]+'''            finishOscA(v,raw,rawSide,bypass,bypassSide,beforeA,beforeSideA,
                       voiceSignature,voiceGain1,voiceWidth1,freq);
'''+s[b:]
a=s.index('            {float mid=raw-beforeB,sidePart=rawSide-beforeSideB;',a)
b=s.index('            }\n            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt',a)
s=s[:a]+'''            finishOscB(v,raw,rawSide,bypass,bypassSide,beforeB,beforeSideB,
                       voiceSignature,voiceGain2,voiceWidth2,freq);
'''+s[b:]
Path('PluginProcessor.osc-post-draft.cpp').write_text(s)
Path('osc-post-draft.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
# Archive reference original lambda body for parity generation; no reconstructed math.
Path('original-post-lambdas.txt').write_text(old)
