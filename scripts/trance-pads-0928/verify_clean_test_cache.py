from pathlib import Path
import hashlib,json
A=Path('release/audit');B=Path('native-vst3/build');p=A/'PAD_HARNESS_CACHE_REUSE.json'
x=json.loads(p.read_text())
def sha(f):
    with f.open('rb') as h:return hashlib.file_digest(h,'sha256').hexdigest()
def one(n):
    q=list(B.rglob(n));assert len(q)==1,(n,q);return q[0]
b=B/'SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/x86_64-win/SPACE INFINITY.vst3'
after={'vst3_sha256':sha(b),'smoke_sha256':sha(one('SpaceInfinitySmoke.exe')),'sound_audit_sha256':sha(one('SpaceInfinitySoundAudit.exe')),'state_host_sha256':sha(one('SpaceInfinityExperimentalStateHost.exe'))}
assert all(after[k]==x['before'][k] for k in ('vst3_sha256','smoke_sha256','state_host_sha256'))
assert after['sound_audit_sha256']!=x['before']['sound_audit_sha256']
x['after']=after;x['test_harness_only_rebuilt']=True
p.write_text(json.dumps(x,indent=2)+'\n')
print('PASSED: only native SoundQualityAudit executable changed, production + smoke + state host unchanged')
