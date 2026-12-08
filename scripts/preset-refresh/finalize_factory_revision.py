"""Record exact shipping audio checks without claiming DAW/listening approval.

The shipping wrapper may add previous-version fingerprints; all sound-state
bytes must still match the frozen native input. Private source names stay out
of this evidence and the public installer.
"""
from pathlib import Path
import argparse,collections,copy,gzip,hashlib,json,math,sys,zipfile
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import review

CONTROLS=('freeMacro0','freeMacro1','freeMacro2','macro0','macro1','macro2')
def read(path):return json.loads(path.read_text())
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def packed(path,value):path.write_bytes(gzip.compress((json.dumps(value,indent=2)+'\n').encode(),mtime=0))
def main():
 p=argparse.ArgumentParser();p.add_argument('selection',type=Path);p.add_argument('native',type=Path);p.add_argument('--selection-proof',type=Path,required=True);p.add_argument('--authored-selection',type=Path,required=True);a=p.parse_args()
 folder=ROOT/'native-vst3/Presets/Factory400';shipping=folder/'Infinity_Factory_400.zip';catalogue=read(folder/'Catalogue.json');recipes=read(folder/'Recipes.json');inputs=read(a.native/'INPUT.json')
 assert inputs['bank_sha256']==sha(a.selection/'Candidates.zip') and inputs['reference_velocity']==127
 authored=read(a.authored_selection/'Recipes.json');selected=read(a.selection/'Recipes.json');assert len(authored)==len(selected)==400
 for old,new in zip(authored,selected):
  old=copy.deepcopy(old);new=copy.deepcopy(new)
  for key in ('gain','presetTrim','presetReferenceGain'):old['settings'].pop(key,None);new['settings'].pop(key,None)
  assert old==new,'Calibration changed a source, voice or performance assignment'
 with zipfile.ZipFile(shipping) as z:entries={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
 with zipfile.ZipFile(a.selection/'Candidates.zip') as z:before={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
 assert set(entries)==set(before)==set(range(1,401)) and all(entries[i]['sha256']==before[i]['sha256'] for i in entries)
 groups={}
 for group in ('collection-max','collection-controls-max','collection-performance'):
  rows={}
  for path in sorted((a.native/group).glob(group+'_*.json')):
   first=int(path.stem.rsplit('_',1)[1]);proof=read(path.with_name('INPUT_'+str(first)+'.json'))
   assert all(proof[k]==inputs[k] for k in inputs)
   for row in read(path):
    i=row['id'];assert i not in rows and row['name']==entries[i]['name'] and row['passed'] and not row['failures'],(group,i,row['failures'])
    if group!='collection-performance':assert row['metrics']['key'].endswith(f'_A{i:03d}')
    row['metrics'].update(native_input_sha256=entries[i]['sha256'],native_bank_sha256=inputs['bank_sha256'],native_report_sha256=sha(path),native_audit_binary_sha256=inputs['audit_binary_sha256'])
    rows[i]=row
  expected={i for i,r in entries.items() if group!='collection-performance' or r['category']=='Pads'}
  assert set(rows)==expected,(group,'incomplete final direct renders',len(rows),len(expected))
  groups[group]=rows
 maxima=groups['collection-max'];controls=groups['collection-controls-max'];cpu=groups['collection-performance'];combined=copy.deepcopy(maxima)
 for i,row in controls.items():
  assert row['metrics']['reference_velocity']==127 and row['metrics']['fresh_instance_per_render'] and row['metrics']['repeat_variation']<1e-6
  combined[i]['metrics']['control_baseline']=row['metrics']['normal']
  if i in cpu:combined[i]['metrics']['pad_overlap']=cpu[i]['metrics']
  for key in CONTROLS:
   assert row['metrics'][key]['audible_change'],(i,key)
   combined[i]['metrics']['control_'+key]=row['metrics'][key]
  combined[i]['metrics']['level_macro_tested']=True
  row.update(shipping_payload_sha256=entries[i]['sha256'],post_fx_scalar_calibration_proven=True,control_test_scope='Direct native render of the exact shipping state at velocity 127; six separate control endpoints, fresh instance for each render.')
 scenes=[s for row in combined.values() for s in row['metrics'].values() if isinstance(s,dict) and 'peak' in s];peak=max(s['pre_safety_peak'] for s in scenes);tp=max(s['true_peak_4x'] for s in scenes)
 assert peak<1 and tp<1,(peak,tp,'Shipping bank still requires headroom work')
 analysis=review.review(recipes,combined,peak_priority=True)
 analysis['static_gain_limits']=read(a.selection/'PRE_CALIBRATION_REVIEW.json').get('static_gain_limits',[])
 exact=[p for p in analysis['similarity_candidates'] if p['exact_audio']];assert not exact,exact
 # Full-FX spectral similarities are disclosed alongside the stronger dry,
 # body and bright core-tone screen; a common ambience tail is not hidden.
 selection=read(a.selection_proof);out=ROOT/'docs/factory-400';packed(out/'NATIVE_RENDER_AUDIT.json.gz',[combined[i] for i in sorted(combined)]);packed(out/'PAD_CPU_AUDIT.json.gz',[cpu[i] for i in sorted(cpu)])
 (out/'FINAL_LEVEL_REVIEW.json').write_text(json.dumps(analysis,indent=2)+'\n')
 categories=dict(collections.Counter(r['category'] for r in entries.values()));cpu_ratios=[r['metrics']['cpu_ratio'] for r in cpu.values()]
 report=dict(status='passed_native_audio',native_version='0.9.13',presets=400,initial_entries_including_init=401,categories=categories,bank_sha256=sha(shipping),exact_shipping_states_with_native_payload_hashes=400,direct_native_rendered_state_payloads=400,shipping_render_scenarios=len(scenes),native_render_failures=0,reference_velocity=127,maximum_pre_safety_peak=peak,maximum_reconstructed_true_peak_4x=tp,maximum_reconstructed_true_peak_dbtp=20*math.log10(tp),exact_audio_duplicates=0,full_fx_spectral_similarity_review_candidates=analysis['similarity_candidates'],similarity_reference='Selection used dry, envelope-normalised body and open-filter spectra at matched fundamental; final full-FX similarities are disclosed separately. Objective screening does not replace listening.',core_selection_counts=selection['sources'],core_similarity_thresholds=dict(weighted_spectral=.985,dry_and_body_min=.98,bright=.99,envelope=.995),reference_performance_lufs=dict(minimum=min(r['metrics']['normal']['lufs'] for r in maxima.values()),maximum=max(r['metrics']['normal']['lufs'] for r in maxima.values())),pad_cpu=dict(presets=len(cpu),maximum_ratio=max(cpu_ratios),median_ratio=sorted(cpu_ratios)[len(cpu_ratios)//2],scope='Same-machine native overlapping four-note chord test, 48 kHz/128 frames; not an FL Studio percentage or a cross-machine guarantee.'),human_listening_approval='pending owner and independent producer listening',audio_identical_recreation_verified=False,windows_daw_validation='pending owner FL Studio testing',windows_validation=dict(status='pending'),validation_scope='Direct final-state repeated/sustained notes, full-macro chord/bass stress, six independent control endpoints at velocity 127, and overlapping pad chords. No historical Windows or audio evidence is relabelled as this revision.')
 (out/'VALIDATION.json').write_text(json.dumps(report,indent=2)+'\n')
 control_out=ROOT/'docs/preset-refresh';packed(control_out/'PERFORMANCE_CONTROL_AUDIT.json.gz',[controls[i] for i in sorted(controls)])
 control_report=dict(presets=400,controls_per_preset=6,independent_control_renders=2400,baseline_and_repeat_renders=800,reference_velocity=127,repeatable_baselines=True,all_controls_produce_measured_audio_changes=True,calibration_only_changes_post_fx_gain_and_descriptive_text=True,direct_shipping_control_renders=True,shipping_bank_sha256=sha(shipping),native_input_bank_sha256=inputs['bank_sha256'],scope='Exact shipping-state controls rendered directly at velocity 127; objective audio changes, not individual listening approval.')
 (control_out/'PERFORMANCE_CONTROLS.json').write_text(json.dumps(control_report,indent=2)+'\n')
 print('Exact shipping payloads:',len(maxima),'normal/stress and',len(controls)*6,'control endpoint scenes;',len(cpu),'pad CPU checks; peak',peak,'true peak',tp)
 print('Full-FX similarity candidates for review:',len(analysis['similarity_candidates']))
if __name__=='__main__':main()
