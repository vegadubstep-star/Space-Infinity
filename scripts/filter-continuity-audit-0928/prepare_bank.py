import hashlib,zipfile,io,json,sys
from pathlib import Path
package=Path(sys.argv[1]);out=Path(sys.argv[2]);report=Path(sys.argv[3])
h=lambda b:hashlib.sha256(b).hexdigest()
assert h(package.read_bytes())=='29a5d29ef0c5de6f67c28660b4fa84fdb7d0a1b155aa76c606bee239f5200dfa'
with zipfile.ZipFile(package) as z:
 assert z.testzip() is None
 b=z.read('Factory/Space-Infinity-Factory-Batch.zip')
assert h(b)=='2666fba7ff9d89670bd937fd26def48cafbbe1c079a375f2014cea0330e364f1'
with zipfile.ZipFile(io.BytesIO(b)) as bank:
 assert bank.testzip() is None
 manifest=json.loads(bank.read('Bank.json'))
 states=manifest['presets'];assert len(states)==119
 for p in states:assert h(bank.read(p['file']))==p['sha256']
 report.mkdir(parents=True,exist_ok=True)
 (report/'bank-proof.json').write_text(json.dumps({'package_sha256':h(package.read_bytes()),'bank_sha256':h(b),'presets':[{'id':p['id'],'name':p['name'],'category':p['category'],'sha256':p['sha256']} for p in states]},indent=2))
out.write_bytes(b)
print('Exact delivered private package and all 119 states verified; no bank modifications')
