"""Calibrate post-FX gain from exact native max/range and macro measurements."""
from pathlib import Path
import argparse,hashlib,json,math,zipfile
ROOT=Path(__file__).resolve().parents[2];p=argparse.ArgumentParser();p.add_argument('audit',type=Path);p.add_argument('--target',type=float,default=.89);p.add_argument('--ids',nargs='+',type=int);a=p.parse_args()
out=ROOT/'native-vst3/Presets/Factory60';recipes=out/'Recipes.json';rows=json.loads(recipes.read_text());bank=out/'Infinity_Factory_60.zip'
inputs=json.loads((a.audit/'INPUTS.json').read_text());assert inputs['bank_sha256']==hashlib.sha256(bank.read_bytes()).hexdigest()
assert inputs['resources_sha256']==hashlib.sha256((ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip').read_bytes()).hexdigest()
with zipfile.ZipFile(bank) as z:manifest={int(r['id'][1:]):r for r in json.loads(z.read('Bank.json'))['presets']}
checks={g:{r['id']:r for r in json.loads((a.audit/(g+'.json')).read_text())} for g in ('max','controls-max')}
selected=set(a.ids or range(1,61));assert all(set(checks[g])==selected for g in checks)
changes=[]
for i,row in enumerate(rows,1):
 if i not in selected:continue
 scenes=[]
 for group in checks:
  record=checks[group][i];assert record['metrics']['native_input_sha256']==manifest[i]['sha256'];assert record['name']==row['name']
  scenes += [(group+'/'+k,v) for k,v in record['metrics'].items() if isinstance(v,dict) and 'peak' in v]
 name,m=max(scenes,key=lambda p:max(p[1]['pre_safety_peak'],p[1]['true_peak_4x']));worst=max(m['pre_safety_peak'],m['true_peak_4x']);assert worst>1e-6 and all(s['finite'] for _,s in scenes)
 shift=20*math.log10(a.target/worst);s=row['settings'];before=dict(reference=s.get('presetReferenceGain',0),gain=s.get('gain',.65),trim=s.get('presetTrim',0))
 reference=max(-48,min(24,before['reference']+shift));remaining=shift-(reference-before['reference']);gain=max(.005,min(1.2,before['gain']*10**(remaining/20)));remaining-=20*math.log10(gain/before['gain']);trim=before['trim']+remaining;assert -20<=trim<=20
 s.update(presetReferenceGain=reference,gain=gain,presetTrim=trim)
 changes.append(dict(id=i,name=row['name'],limiting_scene=name,measured_peak=worst,shift_db=shift,before=before,after=dict(reference=reference,gain=gain,trim=trim),measured_scenes=len(scenes)))
(a.audit/'PRECALIBRATION_RECIPES.json').write_bytes(recipes.read_bytes());recipes.write_text(json.dumps(rows,indent=2)+'\n')
(a.audit/'CALIBRATION.json').write_text(json.dumps(dict(target=a.target,input_bank_sha256=inputs['bank_sha256'],changes=changes),indent=2)+'\n')
print('Calibrated',len(selected),'post-FX gains; native shipping rerender still required.')
