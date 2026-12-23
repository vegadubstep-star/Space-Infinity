from pathlib import Path
import difflib
source=Path('../../candidate17/draft/native-vst3/Source/PluginProcessor.cpp')
s=source.read_text()
a=s
assert '#include "AdjacentTable16.h"' in s
s=s.replace('#include "AdjacentTable16.h"','#include "AdjacentTable16.h"\n#include "NoteContinuation22.h"',1)
old='''        struct NotePostData {
            float raw,rawSide,rawSub,bypass,bypassSide,foundation;
            float voiceGain1,voiceGain2,voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole;
            double voiceG;
        };'''
assert s.count(old)==1
s=s.replace(old,'        using NotePostData=infinity::tile22::NoteContinuation;')
start=s.index('        const auto finishNoteAfterFilter=')
end=s.index('        struct PendingTableNote',start)
section=s[start:end]
# Only the continuation code changes. Other paths retain original state
# accesses. All five reads are now frame-specific.
expect={'*v.env*0.14f':'*data.envelope*0.14f','if(v.subEnvelope>0.f&&':'if(data.subEnvelope>0.f&&','mainVoltageHeadroom(v.subEnvelope,':'mainVoltageHeadroom(data.subEnvelope,','(v.musicalTail.active&&v.env<.055f)':'(data.musicalTailActive&&data.envelope<.055f)'}
for x,y in expect.items():
    assert x in section
    section=section.replace(x,y)
s=s[:start]+section+s[end:]
for x in ['voiceSubLevel,packetNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG}', 'voiceSubLevel,voiceNoise,voiceSignature,voiceFc,voiceRes,voiceOnePole,voiceG}']:
    assert s.count(x)==1
    s=s.replace(x,x[:-1]+',v.env,v.subEnvelope,v.musicalTail.active}')
Path('continuation-draft.patch').write_text(''.join(difflib.unified_diff(a.splitlines(True),s.splitlines(True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
Path('PluginProcessor.continuation-draft.cpp').write_text(s)
