"""Collect final evidence for the numbered refinement pass; never infer missing tests."""
import argparse, hashlib, json, re, subprocess
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('full_run',type=Path);p.add_argument('rechecks',type=Path);p.add_argument('build',type=Path);p.add_argument('pictures',type=Path)
a=p.parse_args();root=Path(__file__).resolve().parents[2];out=root/'docs/fifty-refinements'
rows=re.findall(r'^\| (\d+) \|',(out/'README.md').read_text(),re.M);assert rows==[str(n) for n in range(1,51)]
results={}
for file in (a.full_run,a.rechecks):
 for name,status in re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+(Passed|\*\*\*Failed|\*\*\*Not Run)',file.read_text()):results[name]=status
assert len(results)==33 and all(x=='Passed' for x in results.values()),results
assert '100% tests passed' in a.full_run.read_text() and '100% tests passed' in a.rechecks.read_text()
for target in ('SpaceInfinitySmoke','SpaceInfinity_VST3','SpaceInfinity_Standalone'):assert 'Built target '+target in a.build.read_text(),target
compat=json.loads((out/'COMPATIBILITY.json').read_text());assert compat['all_host_and_response_inventory_fields_identical_to_ecf370d'] and compat['parameters']==10532
source=json.loads((root/'docs/appearance/SPACESTACK_SOURCE.json').read_text())
for section in (source['dsp_sha256'],source['modulation_binding_adaptations_098']['files']):
 for name,digest in section.items():assert hashlib.sha256((root/'native-vst3/Source/SpaceStack'/name).read_bytes()).hexdigest()==digest,name
for n in (100,125,150,175,200):assert (a.pictures/f'Scale_Main_{n}.png').is_file()
artifacts=[]
for path in ('VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so','Standalone/SPACE INFINITY'):
 file=root/'native-vst3/build-linux/SpaceInfinity_artefacts/Release'/path;data=file.read_bytes();assert data[:4]==b'\x7fELF';artifacts.append({'file':path,'sha256':hashlib.sha256(data).hexdigest(),'bytes':len(data),'platform':'Linux x86_64'})
files=subprocess.check_output(['git','diff','ecf370d','--name-only','--','native-vst3/Source'],cwd=root,text=True).splitlines()+['native-vst3/Source/ControlText.h']
report={'status':'local_passed','date':'2026-12-04','base_commit':'ecf370d','documented_refinements':50,'tests':results,'distinct_regressions_passed':33,'validation_scope':'Full native suite plus final UI/entry compatibility rechecks after preserving MIDI-note annotations and native FX text conventions.','host_parameter_count':10532,'original_suite_dsp_helpers_preserved':16,'native_raster_and_transform_scales':[100,125,150,175,200],'pictures':len(list(a.pictures.glob('*.png'))),'artifacts':artifacts,'source_sha256':{f:hashlib.sha256((root/f).read_bytes()).hexdigest() for f in sorted(set(files))},'evidence_sha256':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in (a.full_run,a.rechecks,a.build)},'windows_fl_studio_validation':'Pending physical host, DPI and pointer-capture checks; Linux evidence does not certify Windows.','distribution':'Held; no installer or public release sent.'}
(out/'VALIDATION.json').write_text(json.dumps(report,indent=2)+'\n')
print('Validated fifty documented refinements, 33 distinct passing regressions, both Linux products and unchanged parameter/DSP metadata.')
