"""Validate the documented pass against native test and inventory evidence."""
import argparse,gzip,hashlib,json,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('inventory',type=Path);p.add_argument('tests',type=Path);p.add_argument('build',type=Path);p.add_argument('pictures',type=Path);a=p.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'docs/hundred-refinements'
policies=json.loads((out/'POLICIES.json').read_text());help_rows=json.loads((out/'HELP.json').read_text())
assert len(policies)==len({r['id'] for r in policies})==40 and len(help_rows)==40
rows=re.findall(r'^\| (\d+) \|',(out/'README.md').read_text(),re.M);assert rows==[str(n) for n in range(1,101)]
source=(root/'native-vst3/Source/ControlResponse.h').read_text();help_source=(root/'native-vst3/Source/ControlHelp.h').read_text()
for rule in policies:assert '{"'+rule['id']+'",Curve::'+rule['curve']+',' in source
for id in help_rows:assert 'if(id=="'+id+'")return ' in help_source
baseline=json.loads(gzip.decompress((root/'docs/control-response/PARAMETER_AUDIT.json.gz').read_bytes()))['parameters'];current=json.loads(a.inventory.read_text())['parameters'];assert len(baseline)==len(current)==10532
assert set(help_rows)<={r['id'] for r in current}
fields=('id','name','type','minimum','maximum','host_default','init_value','choices');changed=[]
for x,y in zip(baseline,current):
 for key in fields:assert x.get(key)==y.get(key),(x['id'],key)
 if any(x.get(k)!=y.get(k) for k in ('ui_response','ui_drag_logical_pixels','ui_midpoint_value','native_milliseconds')):changed.append(y['id'])
assert set(changed)=={r['id'] for r in policies},changed
(out/'COMPATIBILITY.json').write_text(json.dumps({'parameter_count':len(current),'all_host_ids_order_ranges_defaults_choices_init_preserved':True,'ui_response_changes':changed,'changed_control_count':len(changed)},indent=2)+'\n')
fx=json.loads((root/'docs/appearance/SPACESTACK_SOURCE.json').read_text())
for name,digest in fx['dsp_sha256'].items():assert hashlib.sha256((root/'native-vst3/Source/SpaceStack'/name).read_bytes()).hexdigest()==digest,name
log=a.tests.read_text();assert '100% tests passed' in log
passed=re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed',log);assert len(passed)>=10,passed
assert 'Built target SpaceInfinitySmoke' in a.build.read_text() and 'Built target SpaceInfinity_VST3' in a.build.read_text() and 'Built target SpaceInfinity_Standalone' in a.build.read_text()
from PIL import Image
pictures=[]
for file in sorted(a.pictures.glob('*.png')):
 with Image.open(file) as im:pictures.append({'file':file.name,'width':im.width,'height':im.height,'sha256':hashlib.sha256(file.read_bytes()).hexdigest()})
assert len(pictures)>=50
for scale in (100,125,150,175,200):assert (a.pictures/f'Scale_Main_{scale}.png').is_file()
(out/'SCREENSHOT_MANIFEST.json').write_text(json.dumps(pictures,indent=2)+'\n')
paths=subprocess.check_output(['git','diff','--name-only','f783aab','--','native-vst3/Source'],cwd=root,text=True).splitlines()
report={'date':'2026-12-06','base_commit':'f783aab','documented_refinements':100,'changed_response_policies':40,'contextual_help_improvements':40,'layout_and_filter_editor_refinements':20,'native_tests_passed':passed,'all_host_metadata_preserved':True,'original_suite_dsp_helpers_preserved':len(fx['dsp_sha256']),'sound_processing_and_presets':'Unchanged; this pass improves access to and adjustment of existing sound controls.','source_sha256':{f:hashlib.sha256((root/f).read_bytes()).hexdigest() for f in paths},'native_captures':len(pictures),'artifacts':{str(f.relative_to(root)):hashlib.sha256(f.read_bytes()).hexdigest() for f in (root/'native-vst3/build-linux/SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so',root/'native-vst3/build-linux/SpaceInfinity_artefacts/Release/Standalone/SPACE INFINITY')},'windows_fl_studio_verification':'Pending physical host testing.','distribution':'Held; no installer or public release delivered.'}
(out/'VALIDATION.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
