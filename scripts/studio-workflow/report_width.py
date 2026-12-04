"""Record scoped sound-polish evidence without claiming a new full-bank audit."""
import argparse,gzip,hashlib,json,math,re
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('baseline',type=Path);parser.add_argument('measurements',type=Path);parser.add_argument('tests',type=Path);parser.add_argument('focused_tests',type=Path);a=parser.parse_args()
root=Path(__file__).resolve().parents[2];out=root/'docs/sound-polish';out.mkdir(exist_ok=True)
assert (a.measurements/'.complete').exists()
old={r['key']:r for p in a.baseline.glob('part-*/Measurements.json') for r in json.loads(p.read_text())['presets']}
rows=sum([json.loads(p.read_text())['presets'] for p in sorted(a.measurements.glob('part-*/Measurements.json'))],[])
expected=json.loads((a.measurements/'Affected.json').read_text());assert {r['key'] for r in rows}=={r['key'] for r in expected}
scenes=('phrase','stress','open_mid','open_full');comparisons=[]
for r in rows:
 assert r['host_parameter_count']==10532
 assert r['file_sha256']==old[r['key']]['file_sha256']
 for scene in scenes:
  data=r[scene];assert all(math.isfinite(data[k]) for k in ('active_level_db','lufs','peak','true_peak_4x','rms'))
  assert data['rms']>1.e-6 and data['peak']<.951 and data['true_peak_4x']<.991
 comparisons.append({'key':r['key'],'name':r['name'],'old_active_level_db':old[r['key']]['phrase']['active_level_db'],'new_active_level_db':r['phrase']['active_level_db'],'default_level_difference_db':r['phrase']['active_level_db']-old[r['key']]['phrase']['active_level_db'],'maximum_true_peak_4x':max(r[s]['true_peak_4x'] for s in scenes),'open_full_relative_to_default_db':r['open_full']['active_level_db']-r['phrase']['active_level_db']})
log=a.tests.read_text();focused=a.focused_tests.read_text()
assert '100% tests passed' in log and re.search(r'(?:0 tests failed|tests passed) out of 33\b',log)
assert '100% tests passed' in focused and re.search(r'(?:0 tests failed|tests passed) out of 5\b',focused)
alias_log='\n'.join(line for line in focused.splitlines() if 'Stereo width alias fraction manual' in line)+'\n'
matches=re.findall(r'Stereo width alias fraction manual ([01]) shape ([01]): ([0-9.e+-]+) -> ([0-9.e+-]+)',alias_log)
assert len(matches)==4
alias=[{'manual_unison':bool(int(manual)),'shape':'Saw' if shape=='0' else 'Pulse','uncorrected_fraction':float(raw),'corrected_fraction':float(clean),'reduction_percent':100*(1-float(clean)/float(raw))} for manual,shape,raw,clean in matches]
assert all(x['reduction_percent']>35 for x in alias)
files=['native-vst3/Source/PluginProcessor.cpp','native-vst3/Source/PluginEditor.cpp']
result={'status':'local_passed','scope':'Existing control arrangement and single-voice oscillator Width; no added host parameters or synthesis/effect modules.','baseline_source':'20e5fe3','new_full_bank_audit':False,'native_regressions':33,'final_layout_focused_regressions':5,'affected_factory_presets':len(rows),'fresh_native_scenes':len(rows)*4,'host_parameters':10532,'maximum_true_peak_4x':max(r[s]['true_peak_4x'] for r in rows for s in scenes),'oscillator_alias_probe':alias,'preset_comparisons':comparisons,'source_sha256':{p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files},'evidence_sha256':{'broad_tests':hashlib.sha256(a.tests.read_bytes()).hexdigest(),'final_focused_tests':hashlib.sha256(a.focused_tests.read_bytes()).hexdigest()},'limitations':'The spectral probe measures a held 3520 Hz saw/pulse stereo difference signal. It compares clean-VCO correction on/off, not subjective sound quality or every wavetable. Phase-offset Width deliberately changes stereo energy; macro and note-dependent level differences are documented. Windows installer verification from the previous commit does not cover this source iteration.'}
(out/'VALIDATION.json').write_text(json.dumps(result,indent=2)+'\n')
with gzip.open(out/'NATIVE_MEASUREMENTS.json.gz','wb') as f:f.write(json.dumps({'presets':rows}).encode())
(out/'BROAD_TESTS.txt').write_text(log);(out/'FINAL_FOCUSED_TESTS.txt').write_text(focused);(out/'STEREO_WIDTH_TESTS.txt').write_text(alias_log)
print(f'Recorded {len(rows)} affected presets, {len(rows)*4} fresh scenes and completed native regressions')
