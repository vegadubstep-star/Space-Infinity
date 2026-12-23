from pathlib import Path
import difflib
orig=Path('PluginProcessor.positive-pair-draft.cpp').read_text()
s=orig
a=s.index('        const auto finishNote=[&]')
b=s.index('            if(infinity::renderdispatch::sourceOf<SynthOnly>(v)==0&&melt>0',a)
c=s.index('            if(filterBatchFrame&&',b)
d=s.index('                const size_t j=2*voiceSlot;',c)
e=s.index('                pendingFilterNotes[voiceSlot]=data;',d)
f=s.index('                return;',e)
# Note mixer may run on note-local time as long as immutable frame controls
# and global noise samples are captured. No filter/global side effects here.
raw=s[b:c]
raw=raw.replace('?freeNoise:', '?frameFreeNoise:').replace('?freeWhite:', '?frameFreeWhite:')
helper='''        // Note-local mixer. The global RNG's actual values are explicit
        // inputs so temporal staging cannot use the end-of-tile noise.
        const auto prepareNoteMixer=[&](Voice& v,NotePostData& data,float frameFreeNoise,float frameFreeWhite){
            auto& raw=data.raw;auto& rawSide=data.rawSide;auto& rawSub=data.rawSub;
            auto& bypass=data.bypass;auto& bypassSide=data.bypassSide;
            const auto voiceGain1=data.voiceGain1,voiceGain2=data.voiceGain2,voiceNoise=data.voiceNoise;
'''+raw+'''        };
        // No filter history is run here. Ownership load/flush and actual
        // integration remain in chronological replay; this packs the
        // original per-note coefficients and input into its destination.
        const auto packFilterInput=[&](size_t voiceSlot,Voice& v,const NotePostData& data,auto& frame){
            const auto raw=data.raw,rawSide=data.rawSide,voiceSignature=data.voiceSignature,
                voiceFc=data.voiceFc,voiceRes=data.voiceRes,voiceOnePole=data.voiceOnePole;
            const double voiceG=data.voiceG;
'''+s[d:e]+'''            frame.mask|=uint32_t(1)<<voiceSlot;
        };
'''
replacement='''            prepareNoteMixer(v,data,freeNoise,freeWhite);
            if(filterBatchFrame&&infinity::renderdispatch::sourceOf<SynthOnly>(v)==0){
                loadFilterNote(voiceSlot,v);
                packFilterInput(voiceSlot,v,data,*filterBankFrame);
                pendingFilterNotes[voiceSlot]=data;
'''
# Original mask update occurred after pending copy. No alias; preserve
# mask commit order exactly by moving it back after the copy.
helper=helper.replace('            frame.mask|=uint32_t(1)<<voiceSlot;\n','')
replacement+='                filterBankFrame->mask|=uint32_t(1)<<voiceSlot;\n'
s=s[:a]+helper+s[a:b]+replacement+s[f:]
Path('PluginProcessor.pipeline-draft.cpp').write_text(s)
Path('mixer-stage-draft.patch').write_text(''.join(difflib.unified_diff(orig.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/native-vst3/Source/PluginProcessor.cpp',tofile='b/native-vst3/Source/PluginProcessor.cpp')))
