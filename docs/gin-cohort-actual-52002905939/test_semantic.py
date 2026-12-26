import sys, zlib, struct, xml.etree.ElementTree as ET
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'scripts'))
from gin_semantic_input_0928 import canonical,ALPHABET,checked_input,sha

def binary(x):
 b=ET.tostring(x,encoding='utf-8');return b'VC2!'+struct.pack('<I',len(b))+b+b'\0'
def encode(b):
 v=bits=0;out=[]
 for c in b:
  v|=c<<bits;bits+=8
  while bits>=6:out.append(ALPHABET[v&63]);v>>=6;bits-=6
 if bits:out.append(ALPHABET[v&63])
 return str(len(b))+'.'+''.join(out)
old='a'*32
new0='b'*32;new1='c'*32

def state(uid, gain='.75',fold=True,old_uid=old,other='0',order=False):
 r=ET.fromstring('<STATE><PARAM id="gain" value="'+gain+'"/><PARAM id="other" value="'+other+'"/></STATE>')
 slots=f'<Slot id="0" type="9" uid="{old_uid}"/>'
 if uid:slots+=f'<Slot id="1" type="10" uid="{uid}"/>'
 ws=f'<Workspace zoom="125"><Fold uid="{uid}"/></Workspace>' if fold and uid else '<Workspace zoom="125"/>'
 rack=ET.fromstring(f'<SpaceStack quality="0"><PARAM id="wet" value=".2"/>{ws}<Chain>{slots}</Chain></SpaceStack>')
 if order:rack.find('Chain')[:]=list(reversed(rack.find('Chain')[:]))
 r.set('spaceStackRack',encode(zlib.compress(binary(rack))));return binary(r)
f=state(None);a=state(new0);b=state(new1)
assert canonical(f,a)[0]==canonical(f,b)[0]
assert canonical(f,a)[1][0]['reason']=='added slot'
for v in (state(new1,gain='.76'),state(new1,fold=False),state(new1,other='1'),state(new1,order=True)):
 assert canonical(f,a)[0]!=canonical(f,v)[0]
try:canonical(f,state(new1,old_uid='d'*32));raise RuntimeError('existing identity not rejected')
except AssertionError:pass
# missing factory uid identity is legal; non-hex or collision fail
f2=state('')
for uid in ('xyz',old):
 try:canonical(f2,state(uid));raise RuntimeError('bad uid not rejected')
 except AssertionError:pass
print('same complete state under fresh UI UID remap exact; gain, other parameter, fold, order differences preserved; old UID changes and invalid/colliding new UID rejected')
