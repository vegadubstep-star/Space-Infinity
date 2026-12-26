"""Retain measured historical load evidence; set a fresh eight-MIDI-note pad qualification."""
import hashlib,json,os,shutil,subprocess
from pathlib import Path
audit=Path('release/audit')
previous=Path('release/prior-probe/release/audit')
parent='5356fc245626d43b5c4846bf359063464b7077a5'
assert subprocess.check_output(['git','rev-parse','HEAD^'],text=True).strip()=='1d353bb5b4396a521c96d7b971662931cf161503'
changed=set(subprocess.check_output(['git','diff','--name-only','HEAD^','HEAD','--','native-vst3'],text=True).splitlines())
assert changed=={'native-vst3/Source/PluginProcessor.cpp','native-vst3/Source/FigBugInfinityStack.h','native-vst3/Tests/EnsembleUnisonSmoke.cpp'},changed
subprocess.run(['git','diff','--quiet','HEAD^','HEAD','--','native-vst3/CMakeLists.txt','native-vst3/ThirdParty','native-vst3/Presets'],check=True)
pinned={
 'FIGBUG_RATE_PROBE.txt':'d6f9cbbafb88e389ce9dfcf09c855edba190886a2a09797d9a2e871491ef11a6',
 'FIGBUG_PREVIOUS_SELECTION.json':'63ca99446278f3fc7f34a6ba0ff30a2455e21d71219b5cb220a100792f02205c',
 'FIGBUG_128_REPEAT_MISS.txt':'74fd8d2d6327037a5722b242cd014211025c01046a1967ef89aa541c711e890f',
 'FIGBUG_RATE_SELECTION.json':'e8f2dacf790b7897e89b61a2be427e56a5040a396ef82413bcf6e38904c2bf38',
 'FIGBUG_INTEGRATED.txt':'205ff688e294aec64d85fe910ee849abb4e939ee58798da8ae624e3d346f318b'}
for name,digest in pinned.items():
    assert hashlib.sha256((previous/name).read_bytes()).hexdigest()==digest,name
prior=json.loads((previous/'FIGBUG_RATE_SELECTION.json').read_text(encoding='utf-8-sig'))
assert prior['commit']==parent and (prior['selected_rate'],prior['selected_block'],prior['selected_target'])==(1,512,16)
assert prior['probe_source_commit']=='d9d39d79e6b0bdc90668f6aa3c7782181dfec112'
assert len(prior['rows'])==72
for name in ('FIGBUG_RATE_PROBE.txt','FIGBUG_PREVIOUS_SELECTION.json','FIGBUG_128_REPEAT_MISS.txt'):
    shutil.copyfile(previous/name,audit/name)
shutil.copyfile(previous/'FIGBUG_RATE_SELECTION.json',audit/'FIGBUG_16NOTE_512_SELECTION.json')
shutil.copyfile(previous/'FIGBUG_INTEGRATED.txt',audit/'FIGBUG_16NOTE_512_REPEAT_FAIL.txt')
path=Path('native-vst3/Source/PluginProcessor.h')
before=path.read_bytes();needle=b'int diagnosticRenderRate=processingOversampling;'
assert before.count(needle)==1 and hashlib.sha256(before).hexdigest()==prior['source_header_before']
after=before.replace(needle,b'int diagnosticRenderRate=1;')
assert hashlib.sha256(after).hexdigest()==prior['source_header_after']
path.write_bytes(after)
report={'rows':prior['rows'],'historical_qualified_configs':prior['qualified_configs'],
 'qualified_configs':[],'qualified_rates':[],'qualification_pending':True,
 'selected_rate':1,'selected_block':512,'selected_target':8,
 'source_header_before':prior['source_header_before'],'source_header_after':prior['source_header_after'],
 'commit':os.environ['GITHUB_SHA'],'probe_source_commit':prior['probe_source_commit'],'probe_source_run':prior['probe_source_run'],
 'probe_sha256':pinned['FIGBUG_RATE_PROBE.txt'],'prior_repeat_miss_sha256':pinned['FIGBUG_128_REPEAT_MISS.txt'],
 'prior_16_failure_sha256':pinned['FIGBUG_INTEGRATED.txt'],'prior_16_source_run':'51993653717','prior_16_source_commit':parent,
 'selection_reason':'Fresh qualification of two overlapping four-note chords, eight unison taps per oscillator; no polyphony cap. Previous 16-note repeat on slower Windows runner exceeded deadlines; earlier 128 repeat also missed. Historical runs use the pre-mono-anchor DSP; their evidence is not qualification of this revision. Restore Infinity Ensemble centre/outer geometry in the Gin table bridge; basic Gin plan unchanged. Both fresh repeats and unchanged native ensemble acceptance criteria must pass.'}
(audit/'FIGBUG_RATE_SELECTION.json').write_text(json.dumps(report,indent=2)+'\n')
with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8')as fh:fh.write('FIGBUG_RATE=1\nFIGBUG_BLOCK=512\nFIGBUG_TARGET_NOTES=8\n')
print('SELECTED FRESH TEST: 1x, 512 samples, eight overlapping MIDI notes, two four-note chords, eight independent taps per oscillator. Historical data retained; fresh qualification pending.',flush=True)
