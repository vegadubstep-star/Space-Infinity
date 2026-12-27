import csv,collections,math,json,hashlib,zipfile,io,sys
from pathlib import Path
root=Path(sys.argv[1]);package=Path(sys.argv[2])
def sha(b):return hashlib.sha256(b).hexdigest()
p=root/'actual.zip'
assert p.stat().st_size==54105 and sha(p.read_bytes())=='509de26e62a9e20938c1e71f79f2e0ce60776739b480ed9caa4c6446eec13659'
with zipfile.ZipFile(p) as z:
 assert len(z.infolist())==4 and z.testzip() is None
 for name in z.namelist():assert z.read(name)==(root/name).read_bytes()
assert sha(package.read_bytes())=='29a5d29ef0c5de6f67c28660b4fa84fdb7d0a1b155aa76c606bee239f5200dfa'
with zipfile.ZipFile(package) as z:
 assert z.testzip() is None
 b=z.read('Factory/Space-Infinity-Factory-Batch.zip')
assert sha(b)=='2666fba7ff9d89670bd937fd26def48cafbbe1c079a375f2014cea0330e364f1'
with zipfile.ZipFile(io.BytesIO(b)) as z:
 assert z.testzip() is None
 m=json.loads(z.read('Bank.json'));assert len(m['presets'])==119
 for x in m['presets']:assert sha(z.read(x['file']))==x['sha256']
 proof=json.loads((root/'bank-proof.json').read_text())
 assert proof['presets']==[{k:x[k] for k in ('id','name','category','sha256')} for x in m['presets']]
r=list(csv.DictReader((root/'filter-audit.csv').open()))
assert len(r)==492 and len({(x['index'],x['case'],x['rate'],x['block'],x['mode']) for x in r})==492
num=[c for c in r[0] if c not in ('name','category')]
for x in r:
 assert all(math.isfinite(float(x[c])) for c in num)
 assert int(x['visits'])==int(x['sameGeneration'])+int(x['newGeneration']) and int(x['visits'])>0
 assert int(x['ages'])==int(x['callbacks'])*int(x['block'])
 assert int(x['invalid'])==int(x['alloc'])==int(x['frees'])==0
 for c,event,field in [('maxTarget','target','target'),('maxSmooth','smooth','smooth')]:
  if float(x[c])>0:
   a,b=(x[event+'_'+i+'_age'] for i in ('before','after'));assert int(b)==int(a)+1
   for k in ('generation','slot'):assert x[event+'_before_'+k]==x[event+'_after_'+k]
   a,b=(float(x[event+'_'+i+'_'+field]) for i in ('before','after'))
   assert abs((b-a)/a-float(x[c]))<1.e-6
expected=collections.Counter((x['name'].replace(',',';'),x['category'].replace(',',';')) for x in proof['presets'])
for i in range(3):
 g=[x for x in r if int(x['case'])==i];assert len(g)==119
 assert collections.Counter((x['name'],x['category']) for x in g)==expected
 assert {(int(x['rate']),int(x['block'])) for x in g}=={(48000,[512,128,256][i])}
g=[x for x in r if x['case']=='3'];assert len(g)==135
assert {(int(x['mode']),int(x['rate']),int(x['block'])) for x in g}=={(m,s,b) for m in range(15) for s in (44100,48000,96000) for b in (128,256,512)}
print('Verified all 492 identities, finite numeric fields, exact bank/state hashes, lifecycle counts, trace maxima, zero allocations/frees.')
a={x['index']:x for x in r if x['case']=='0'};b={x['index']:x for x in r if x['case']=='1'}
fields=['visits','shared','sameGeneration','newGeneration','staticVisits','maxStaticTarget','maxTarget','maxSmooth','target025','target10','smooth025','smooth10','inputStep','primaryStep','bypassStep']+[k for k in num if k.startswith(('target_before_','target_after_','smooth_before_','smooth_after_'))]
assert all(a[i][c]==b[i][c] for i in a for c in fields)
print('Wet 512 and dry 128 observations of pre-FX primary path exactly equal for all 119.')
for i in range(4):
 g=[x for x in r if int(x['case'])==i]
 sums={c:sum(int(x[c]) for x in g) for c in ('visits','shared','staticVisits','target025','target10','smooth025','smooth10','callbacks','misses','alloc','frees')}
 maxima={c:max(float(x[c]) for x in g) for c in ('maxStaticTarget','maxTarget','maxSmooth','primaryStep','postStep','peak','p99','maxMs')}
 print(i,len(g),sums,maxima)
assert all(float(x['maxStaticTarget'])==float(x['maxTarget'])==float(x['maxSmooth'])==0 for x in r if x['case']=='2')
print('No frozen target excursion, no positive same-generation smoothed cutoff jump. Not a proof of reported FL anomaly absence; all prior authored states levelMatch off, upgrade off; no full user-bank or real DAW proof.')
