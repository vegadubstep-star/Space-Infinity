from pathlib import Path
import difflib
a=Path('PluginProcessor.frame-draft.cpp').read_text()
s=a
begin=s.index('            if(localModulation&&!voiceSpecificLfos)voiceModulation=sharedMovingModulation;')
end=s.index('            float raw=0, rawSide=0,rawSub=0,bypass=0,bypassSide=0,foundation=0;',begin)
stage=s[begin:end]
retire='if(v.released&&v.env<(v.musicalTail.active?.0003f:.0001f)){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}'
assert stage.count(retire)==1
stage=stage.replace(retire,'if(v.released&&v.env<(v.musicalTail.active?.0003f:.0001f))return false;')
level=next(l for l in stage.splitlines(True) if 'const auto levelForVoice=' in l)
# Explicit per-frame continuation. Keep references to shared control arrays
# local to the preparation lambda. Snapshot their values for downstream.
fields=[
 ('std::array<float,3>','voiceLfoValues'),
 ('std::array<float,28>','movingModulation'),
 ('float','voiceSubLevel'),('float','voiceSignature'),
 ('float','filterEnv'),('float','voiceFc'),('double','voiceG'),
 ('float','voiceOnePole'),('float','voiceRes'),('float','voiceDetune'),
 ('float','baseGain1'),('float','baseGain2'),('float','layerGainA'),('float','layerGainB'),
 ('float','voiceGain1'),('float','voiceGain2'),('float','voiceWidth1'),('float','voiceWidth2'),
 ('std::array<float,2>','drift'),('float','pitchOffset'),('double','playbackStep')]
fields_code=''.join('            '+ty+' '+name+';\n' for ty,name in fields)
names=', '.join(name for _,name in fields)
wrapper='''        // Prepare one note through the envelope, coefficient, layer,
        // glide and drift stages. Retirement is a decision only. The
        // caller commits retireVoice after previous frame output is
        // canonical; this preserves the existing immediate path.
        struct NoteSetup {
'''+fields_code+'''        };
        const auto prepareNote=[&](size_t voiceSlot,Voice& v,NoteSetup& setup){
'''+stage+'''            setup={'''+names+'''};
            return true;
        };
'''
replacement='''            NoteSetup setup;
            if(!prepareNote(voiceSlot,v,setup)){retireVoice(v);sumVoice(voiceSlot,v.lastL,v.lastR);continue;}
'''+''.join('            const auto& '+name+'=setup.'+name+';\n' for _,name in fields)+level
# lambda body must be in scope of frame local things and before original
# voice loop. No call is moved in time.
loop=s.index('        for(size_t workSlot=0;workSlot<voiceWork.count;){',s.index('const auto captureRenderFrame='))
s=s[:begin]+replacement+s[end:]
s=s[:loop]+wrapper+s[loop:]
Path('note-stage-draft.patch').write_text(''.join(difflib.unified_diff(a.splitlines(True),s.splitlines(True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
Path('PluginProcessor.note-draft.cpp').write_text(s)
