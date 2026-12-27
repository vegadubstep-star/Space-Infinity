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
