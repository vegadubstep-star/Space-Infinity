"""Merge fresh native scenarios; flag level/similarity concerns without inventing listening approval."""
import argparse,json,math,statistics,hashlib,gzip,csv
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('folder',type=Path);p.add_argument('output',type=Path);p.add_argument('--replacements',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
rows=[]
for file in sorted(a.folder.glob('*.json')):
 if file.name.startswith(('matrix_','bank_')):rows+=json.loads(file.read_text())
if a.replacements:
 replacement=json.loads(a.replacements.read_text());byid={r['id']:r for r in rows};assert len(byid)==len(rows)
 for r in replacement:assert r['id'] in byid and byid[r['id']]['metrics']['key']==r['metrics']['key'];byid[r['id']]=r
 rows=list(byid.values())
rows.sort(key=lambda x:x['id']);assert [r['id'] for r in rows]==list(range(1,501)),[r['id'] for r in rows]
failed=[r for r in rows if not r['passed']];bank=[r for r in rows if r['group']=='factory preset'];assert len(bank)==300
by_role={};fade=[];mono=[]
for r in bank:
 m=r['metrics'];n=m['normal'];role=m['category'];by_role.setdefault(role,[]).append({'key':m['key'],'name':r['name'],'lufs':n['lufs'],'stress_lufs':m['stress']['lufs'],'true_peak_4x':n['true_peak_4x'],'stress_peak_4x':m['stress']['true_peak_4x']})
 if n['first_hit_rms']>1e-5 and n['third_hit_rms']<n['first_hit_rms']*.5:fade.append({'key':m['key'],'name':r['name'],'third_to_first_db':20*math.log10(max(1e-12,n['third_hit_rms']/n['first_hit_rms']))})
 if 'bass' in role.lower() and n['low_band_correlation']<.2:mono.append({'key':m['key'],'name':r['name'],'low_band_correlation':n['low_band_correlation']})
def cosine(x,y):return sum(a*b for a,b in zip(x,y))/max(1e-30,math.sqrt(sum(a*a for a in x)*sum(b*b for b in y)))
pairs=[]
for i,r in enumerate(bank):
 for s in bank[i+1:]:
  x=r['metrics'];y=s['metrics']
  spec=cosine(x['normal']['spectrum'],y['normal']['spectrum']);env=cosine(x['normal']['envelope'],y['normal']['envelope'])
  if spec>.997 and env>.995:pairs.append({'a':x['key'],'a_name':r['name'],'b':y['key'],'b_name':s['name'],'spectrum_cosine':spec,'envelope_cosine':env,'loudness_difference_lu':abs(x['normal']['lufs']-y['normal']['lufs']),'status':'candidate for comparative audition; similarity is not proof of identity'})
pairs.sort(key=lambda r:r['spectrum_cosine']*r['envelope_cosine'],reverse=True)
roles={role:{'count':len(items),'median_lufs':statistics.median(x['lufs'] for x in items),'minimum_lufs':min(x['lufs'] for x in items),'maximum_lufs':max(x['lufs'] for x in items),'presets':items} for role,items in by_role.items()}
sampler=[r for r in rows if r['group']=='sampler fidelity'];groups={}
for r in rows:g=groups.setdefault(r['group'],dict(cases=0,passed=0));g['cases']+=1;g['passed']+=int(r['passed'])
report={'date':'2026-12-06','native_render_scenarios':500,'passed':500-len(failed),'require_investigation':len(failed),'groups':groups,'low_frequency_fidelity_max_abs_error_db':max(r['metrics']['max_source_error_db'] for r in sampler if r['metrics']['source_hz']<=100),'high_frequency_fidelity_max_abs_error_db':max(r['metrics']['max_source_error_db'] for r in sampler if r['metrics']['source_hz']>=8000),'roles':roles,'repeated_note_level_flags':fade,'bass_mono_flags':mono,'similarity_candidates':pairs,'failures':failed,'limitations':['Automated renders are not 500 human listening approvals.','LUFS comparisons apply to the fixed 48 kHz authoring phrase; they do not guarantee identical loudness in every performance.','4x reconstructed peaks are measured; all possible inter-sample peaks cannot be guaranteed.','Windows/FL Studio host testing requires that platform and is not certified by this Linux run.']}
for file,data in [('SUMMARY.json',report),('SCENARIOS.json',rows),('SIMILARITY.json',pairs)]: (a.output/file).write_text(json.dumps(data,indent=2)+'\n')
print('500 scenarios:',500-len(failed),'passed;',len(failed),'investigate;',len(pairs),'similarity candidates;',len(fade),'repeated-note flags;',len(mono),'bass mono flags')

with gzip.GzipFile(filename=str(a.output/'SCENARIOS.json.gz'),mode='wb',mtime=0) as f:f.write((a.output/'SCENARIOS.json').read_bytes())
fields=['id','group','name','category','lufs','rms','true_peak_4x','low_band_correlation','passed']
with (a.output/'SCENARIOS.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fields,lineterminator='\n');w.writeheader()
 for r in rows:
  m=r['metrics'];n=m.get('normal',m);w.writerow({'id':r['id'],'group':r['group'],'name':r['name'],'category':m.get('category',''),'lufs':n.get('lufs',''),'rms':n['rms'],'true_peak_4x':n['true_peak_4x'],'low_band_correlation':n['low_band_correlation'],'passed':r['passed']})
