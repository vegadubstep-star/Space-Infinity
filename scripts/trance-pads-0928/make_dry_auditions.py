"""Create independent dry-only diagnostic bank. Never packaged."""
import copy,hashlib,json,pathlib,sys,zipfile,zlib
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent.parent))
from revoice_factory_0924 import parse,binary,decode,encode
a,b=map(pathlib.Path,sys.argv[1:])
def sha(x):return hashlib.sha256(x).hexdigest()
with zipfile.ZipFile(a) as z:
 m=json.loads(z.read('Bank.json'));changed={}
 for r in m['presets']:
  if r['category']!='Pads':continue
  q=parse(z.read(r['file']))
  rack=parse(zlib.decompress(decode(q.get('spaceStackRack'))))
  for c in rack.findall('Chain'):
   for slot in list(c):c.remove(slot)
  q.set('spaceStackRack',encode(zlib.compress(binary(rack),6)))
  for n in q.findall('PARAM'):
   if n.get('id') in ('compEnabled','delayEnabled','reverbEnabled','chorusEnabled','flangerEnabled','phaserEnabled','convolverEnabled','distEnabled','eqEnabled','gateEnabled','pumpEnabled','SS_Wet'):
    n.set('value','0')
  q.set('presetFxPresence','0')
  data=binary(q);changed[r['file']]=data;r['sha256']=sha(data)
 assert len(changed)==26
 with zipfile.ZipFile(b,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
  for info in z.infolist():
   d=changed.get(info.filename)
   if d is None:d=json.dumps(m,indent=2,ensure_ascii=False).encode() if info.filename=='Bank.json' else z.read(info.filename)
   out.writestr(copy.copy(info),d)
with zipfile.ZipFile(b) as z:assert z.testzip() is None
print('Dry-only diagnostic 26 states, never installer resource',sha(b.read_bytes()))
