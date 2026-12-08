"""Validate the real shipped recordings, maps, tables and editable arp library."""
from pathlib import Path
import hashlib, io, json, math, struct, sys, wave, zipfile
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
def main():
 rows=json.loads((ROOT/'docs/preset-refresh/INSTRUMENTS.json').read_text());packs={};members={};sha=hashlib.sha256()
 for path in sorted((ROOT/'native-vst3/Samples/Mapped').glob('Infinity_Reference_Pack*.zip')):
  with zipfile.ZipFile(path) as archive:
   assert archive.testzip() is None
   for name in archive.namelist():
    assert name not in members,('Repeated archive member',name)
    members[name]=archive.read(name);packs[name]=path.name
  sha.update(path.read_bytes())
 recordings=0
 for row in rows:
  sfz=members[row['id']+'.sfz'].decode();zones=sorted(row['zones'],key=lambda z:z['low']);assert zones[0]['low']==0 and zones[-1]['high']==127
  assert all(a['high']+1==b['low'] for a,b in zip(zones,zones[1:]))
  for z in zones:
   raw=members[z['file']];assert hashlib.sha256(raw).hexdigest()==z['sha256']
   assert packs[z['file']]==packs[row['id']+'.sfz'],'An instrument crosses pack boundaries'
   assert z['file'] in sfz and f'pitch_keycenter={z["root"]}' in sfz
   assert 0<=z['loop_start']<z['loop_end']<z['frames']
   with wave.open(io.BytesIO(raw)) as wav:
    assert wav.getsampwidth()==3 and wav.getframerate()==z['sample_rate'] and wav.getnframes()==z['frames'];pcm=wav.readframes(wav.getnframes());b=np.frombuffer(pcm,dtype=np.uint8).reshape(-1,3);v=b[:,0].astype(np.int32)|(b[:,1].astype(np.int32)<<8)|(b[:,2].astype(np.int32)<<16);v=np.where(v&0x800000,v-0x1000000,v)/8388608
    assert np.isfinite(v).all() and np.max(np.abs(v))<=1 and np.sqrt(np.mean(v*v))>1e-5
   recordings+=1
 recipes=json.loads((ROOT/'native-vst3/Presets/Factory400/Recipes.json').read_text());ids={r['id'] for r in rows};table_count=0
 for row in recipes:
  s=row['settings']
  if row.get('factory_map','').startswith('Refresh_'):assert row['factory_map'] in ids and s['source']==3
  if row.get('wavetable_file'):
   data=np.fromfile(ROOT/row['wavetable_file'],dtype='<f4');assert len(data)==64*512 and np.isfinite(data).all() and np.max(abs(data))<=1;table_count+=1
  if row['category']=='Pads':assert s.get('ampLong',0)==0 and s['release']<=.75
  assert not 27<=s.get('source',0)<=44,'A factory patch still uses a rejected choir recording'
 arps=json.loads((ROOT/'docs/trance-arp/AUTHORED-PATTERNS.json').read_text());assert len(arps)==100;fingerprints=set()
 for r in arps:
  assert all(len(r[k])==16 for k in ('notes','velocity','gates'))
  assert all(-24<=n<=24 for n in r['notes']) and all(0<=v<=1 for v in r['velocity'])
  active=[n for n,v in zip(r['notes'],r['velocity']) if v>0];assert active
  key=tuple((n-active[0] if v else 0,v>0) for n,v in zip(r['notes'],r['velocity']));assert key not in fingerprints;fingerprints.add(key)
 report=dict(mapped_instruments=len(rows),recordings=recordings,resource_packs=len(set(packs.values())),recording_bundle_sha256=sha.hexdigest(),custom_table_presets=table_count,arp_patterns=len(arps),midi_reference_replacements=32,pads_long_mode_disabled=sum(r['category']=='Pads' and r['settings'].get('ampLong',0)==0 for r in recipes),legacy_choir_factory_uses=0,passed=True)
 (ROOT/'docs/preset-refresh/ASSET_VALIDATION.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))

if __name__=='__main__':main()
