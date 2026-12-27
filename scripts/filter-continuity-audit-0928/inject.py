from pathlib import Path
import shutil, hashlib
root=Path('native-vst3')
here=Path(__file__).resolve().parent
def replace(s,a,b):
 assert s.count(a)==1,(a,s.count(a))
 return s.replace(a,b,1)
p=root/'Source/PluginProcessor.cpp'
s=p.read_text(encoding='utf-8')
assert 'filteraudit0928' not in s
s=replace(s,'#include "SharedCutoffTarget.h"','#include "SharedCutoffTarget.h"\n#include "FilterContinuityTrace0928.h"')
s=replace(s,'    for(int s=0;s<b.getNumSamples();++s){\n        const auto& scalar=scalarFrame.next(readScalarFrame);','    for(int s=0;s<b.getNumSamples();++s){\n        if(filteraudit0928::trace)filteraudit0928::trace->tick();\n        const auto& scalar=scalarFrame.next(readScalarFrame);')
s=replace(s,'            visualCutoff=voiceFc;visualResonance=voiceRes;','''            if(auto* f=filteraudit0928::trace)f->observe(int(voiceSlot),uint64_t(v.age),v.note,filterMode,v.curvedFilter.stage,v.released,shareCutoff,targetVoiceFc,voiceFc,fc,filterEnv,movingModulation[1],filterAmount,v.env,voiceRes);
            visualCutoff=voiceFc;visualResonance=voiceRes;''')
s=replace(s,'            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);','''            if(auto* f=filteraudit0928::trace)f->audio(int(voiceSlot),uint64_t(v.age),raw,filtered,bypass);
            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);''')
p.write_text(s,encoding='utf-8')
sfile=root/'Tests/Smoke.cpp';s=sfile.read_text(encoding='utf-8')
s=replace(s,'#include "FigBugIntegratedSmoke.h"','#include "FigBugIntegratedSmoke.h"\n#include "FilterContinuityBank0928.h"')
key='    if(argc>1&&juce::String(argv[1])=="--figbug-integrated-0928")return figbugintegrated::run();'
s=replace(s,key,'    if(argc>2&&juce::String(argv[1])=="--filter-continuity-bank-0928")return filteraudit0928::run(juce::File(argv[2]));\n'+key)
sfile.write_text(s,encoding='utf-8')
shutil.copyfile(here/'FilterContinuityTrace0928.h',root/'Source/FilterContinuityTrace0928.h')
shutil.copyfile(here/'FilterContinuityBank0928.h',root/'Tests/FilterContinuityBank0928.h')
print('Exact original source anchors verified; diagnostic-only trace injection')
