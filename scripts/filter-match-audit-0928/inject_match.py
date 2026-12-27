from pathlib import Path
import shutil
here=Path(__file__).resolve().parent
root=Path('native-vst3')
def replace(s,a,b):
    assert s.count(a)==1,(a,s.count(a))
    return s.replace(a,b,1)
p=root/'Source/PluginProcessor.cpp'
s=p.read_text(encoding='utf-8')
assert 'filtermatch0928' not in s
s=replace(s,'#include "SharedCutoffTarget.h"','#include "SharedCutoffTarget.h"\n#include "FilterMatchTrace0928.h"')
s=replace(s,'            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);','''            if(auto* t=filtermatch0928::trace)t->voice(int(voiceSlot),uint64_t(v.age),v.note,shareCutoff,targetVoiceFc,voiceFc,raw,rawSide,filtered,filteredSide,bypass,bypassSide);
            if(voiceSignature>0)v.signature.resonanceBody(filtered,filteredSide,voiceSignature,filterMode,voiceRes,voiceFc,signatureCoefficients);''')
s=replace(s,'            if(matchFilter){float inputMid=raw+rawSub+bypass;','            if(matchFilter||filtermatch0928::trace){float inputMid=raw+rawSub+bypass;')
# Disabled follower originally receives zero power; keep that semantic even with observation.
s=replace(s,'const float matched=studioFlow?filterLevelMatch.process(matchFilter,filterInputPower,filterOutputPower):1;','''const float matched=studioFlow?filterLevelMatch.process(matchFilter,matchFilter?filterInputPower:0,matchFilter?filterOutputPower:0):1;
        if(auto* t=filtermatch0928::trace)t->frame(matchFilter,filterInputPower,filterOutputPower,matched,out,side);''')
p.write_text(s,encoding='utf-8')
p=root/'Tests/Smoke.cpp';s=p.read_text(encoding='utf-8')
s=replace(s,'#include "FigBugIntegratedSmoke.h"','#include "FigBugIntegratedSmoke.h"\n#include "FilterMatchBank0928.h"')
key='    if(argc>1&&juce::String(argv[1])=="--figbug-integrated-0928")return figbugintegrated::run();'
s=replace(s,key,'    if(argc>2&&juce::String(argv[1])=="--filter-match-bank-0928")return filtermatch0928::run(juce::File(argv[2]));\n'+key)
p.write_text(s,encoding='utf-8')
shutil.copyfile(here/'FilterMatchTrace0928.h',root/'Source/FilterMatchTrace0928.h')
shutil.copyfile(here/'FilterMatchBank0928.h',root/'Tests/FilterMatchBank0928.h')
print('Exact shipped processor and Smoke anchors verified; diagnostic only')
