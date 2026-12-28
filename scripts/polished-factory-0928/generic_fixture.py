#!/usr/bin/env python3
"""Public-safe structural test only. No user bank, no new sound content."""
import sys,zipfile,struct,xml.etree.ElementTree as E,hashlib,json,random
from pathlib import Path
src,out=map(Path,sys.argv[1:3])
with zipfile.ZipFile(src) as z:
 m=json.loads(z.read('Bank.json'));p=m['presets'][0];b=z.read(p['file']);assert hashlib.sha256(b).hexdigest()==p['sha256']
root=E.fromstring(b[8:8+struct.unpack('<I',b[4:8])[0]])
rows=[]
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for i in range(1,201):
  ident=f'TEST{i:03d}';name=f'Generic migration fixture {i:03d}'
  root.set('presetDisplayName',name);root.set('presetKey','Uuser_OT_Factory_200_'+ident)
  xml=E.tostring(root,encoding='utf-8',xml_declaration=True)
  state=b'VC2!'+struct.pack('<I',len(xml))+xml+b'\0'
  path='Presets/'+ident+'.sipreset';rows.append(dict(id=ident,name=name,file=path,category=('Bass','Lead','Pads','Bass - Acid','Pluck','Stabs','Arps & Sequences','Keys','Choir & Voices','Instruments')[(i-1)%10],sha256=hashlib.sha256(state).hexdigest()));z.writestr(path,state)
 z.writestr('Bank.json',json.dumps(dict(format='SPACE_INFINITY_BANK_V2',minimum_version='0.9.28',id='OT_Factory_200',name='Generic test fixture only',presets=rows)))
 z.writestr('SizeGateFixture.bin',random.Random(200).randbytes(9*1024*1024),compress_type=zipfile.ZIP_STORED)
assert out.stat().st_size>8*1024*1024
with zipfile.ZipFile(out) as z:assert z.testzip() is None

# Optional second 224-slot bank: previous and revised generic fixture only.
if len(sys.argv)>3:
 revision=Path(sys.argv[3]);retired_ids={'TEST001','TEST004','TEST006'}
 with zipfile.ZipFile(out) as src2:
  old=json.loads(src2.read('Bank.json')); lookup={p['id']:p for p in old['presets']};new=[]
  with zipfile.ZipFile(revision,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as dst:
   for i in [j for j in range(1,201) if f'TEST{j:03d}' not in retired_ids]+list(range(201,228)):
    ident=f'TEST{i:03d}';prev=lookup.get(ident);base=prev or lookup['TEST010'];data=src2.read(base['file']);r=E.fromstring(data[8:8+struct.unpack('<I',data[4:8])[0]])
    name=f'Revised generic fixture {i:03d}';r.set('presetDisplayName',name);r.set('presetKey','Uuser_OT_Factory_200_'+ident)
    xml=E.tostring(r,encoding='utf-8',xml_declaration=True);state=b'VC2!'+struct.pack('<I',len(xml))+xml+b'\0';path='Presets/'+ident+'.sipreset'
    row=dict(id=ident,name=name,file=path,category=base['category'],sha256=hashlib.sha256(state).hexdigest())
    if prev:row['previous_sha256']=prev['sha256']
    if ident=='TEST005':row['authorised_source_sha256']=prev['sha256']
    if ident in ('TEST201','TEST202'):
     row['promoted_user_key']='Uuser_generic_promote_'+ident
     row['promoted_user_sha256']=lookup['TEST010']['sha256']
    new.append(row);dst.writestr(path,state)
   dst.writestr('Bank.json',json.dumps({**old,'name':'Revised generic test fixture only','factory_revision':'orbital-final-224-v1','retired_factory_slots':[dict(id=i,sha256=lookup[i]['sha256']) for i in sorted(retired_ids)],'presets':new}))
  assert len(new)==224 and len({r['id'] for r in new})==224
 with zipfile.ZipFile(revision) as z:assert z.testzip() is None

# Successor fixture retains every other state exactly, with historical retirement proof.
if len(sys.argv)>4:
 final=Path(sys.argv[4])
 with zipfile.ZipFile(revision) as source:
  manifest=json.loads(source.read("Bank.json"));removed=next(r for r in manifest["presets"] if r["id"]=="TEST204")
  manifest["presets"]=[r for r in manifest["presets"] if r["id"]!=removed["id"]]
  manifest["factory_revision"]="orbital-final-223-v2"
  manifest["retired_factory_slots"].append(dict(id=removed["id"],sha256=hashlib.sha256(b"synthetic latest revision").hexdigest(),previous_sha256s=[removed["sha256"]]))
  with zipfile.ZipFile(final,"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as dest:
   for row in manifest["presets"]:dest.writestr(row["file"],source.read(row["file"]))
   dest.writestr("Bank.json",json.dumps(manifest))
  assert len(manifest["presets"])==223
 with zipfile.ZipFile(final) as z:assert z.testzip() is None
