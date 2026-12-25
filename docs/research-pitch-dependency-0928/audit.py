"""Scoped source-dependency inventory; not a proof for arbitrary future code.
Run from workspace with the exact CI-injected U source and retrieved headers.
"""
import hashlib,pathlib,re,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
root=pathlib.Path(__file__).parent
c=(root/'SharedVoiceControls.h').read_text()
k=(root/'PreparedNoteKinetics.h').read_text()
def inventory(name,src,pattern):
    rows=[(i+1,l.strip()) for i,l in enumerate(src.splitlines()) if re.search(pattern,l)]
    print(f'{name}: {len(rows)} lines')
    for i,l in rows: print(f'{i}: {l}')
    return rows
print('processor SHA256',hashlib.sha256(p.read_bytes()).hexdigest())
for p in (root/'SharedVoiceControls.h',root/'PreparedNoteKinetics.h'):
    print(p.name,hashlib.sha256(p.read_bytes()).hexdigest())
indices=set(map(int,re.findall(r'\bm\[(\d+)\]',c)))
print('SharedVoiceControls fixed indices:',sorted(indices))
assert indices=={2,4,8,9,10,12,13,15,16}
assert not re.search(r'\bm\[(?!\d+\])',c)
assert 'modulation' not in k.lower()
rows=inventory('movingModulation references',s,r'\bmovingModulation\b')
pitch=[(i,l) for i,l in rows if re.search(r'movingModulation\[25\]',l)]
assert len(pitch)==2
assert 'sampleMotion' not in pitch[0][1] and 'pitchOffset+4' in pitch[0][1]
assert 'pitchExponent' in pitch[1][1]
assert len([l for _,l in rows if re.search(r'\bmovingModulation\b(?!\s*\[)',l)])==2 # declaration, prepare
inventory('FX block route uses',s,r'\bfxModulation\b')
inventory('note dependency gate and pitch cache',s,r'localMotionOnly|pitchExponent|sampleMotion|filterKeyOctaves\(v.pitch')
assert 'dst!=2&&dst!=23' in s and 'dst==26||dst==27' in s
print('Static audit PASS; no actual parity or callback claim.')
