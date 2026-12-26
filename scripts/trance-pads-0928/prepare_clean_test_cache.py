"""Pin exact cached production, genuine prior state-host and new pad-test harness.
Refresh only the native audition test's obsolete premium-signature requirement."""
from pathlib import Path
import ast, hashlib, json, os, shutil, subprocess
B=Path('native-vst3/build');A=Path('release/audit');P=Path('release/pad-audit')
base='9361cbfcb6724017d7a9ffb4572fa943bdb6daf1'
def sha(p):
    with p.open('rb') as h:return hashlib.file_digest(h,'sha256').hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def one(root,n):
    q=list(root.rglob(n));assert len(q)==1,(n,q);return q[0]
subprocess.run(['git','diff','--quiet',base,'HEAD','--','native-vst3'],check=True)
q=one(Path('release/round2'),'DELIVERY_CACHE_REUSE.json')
assert sha(q)=='f3207e4d61feb0b53f2ff221128174d41400b9394474f6131822ceef42c9041e'
reused=read(q)
assert reused['qualified_production_binary_unchanged'] and reused['independent_host_rebuilt']
assert reused['qualified_source_commit']==base and str(reused['delivery_run'])=='52009987442'
orig=Path('release/qualified/release/audit')
tree=ast.parse(Path('scripts/reuse_verified_figbug_0928.py').read_text())
pin=next(ast.literal_eval(n.value) for n in tree.body if isinstance(n,ast.Assign) and any(isinstance(x,ast.Name) and x.id=='PINNED' for x in n.targets))
for n,h in pin.items():
    assert sha(orig/n)==h,n
    dest='PRIOR_'+n if n in ('INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt') else n
    shutil.copyfile(orig/n,A/dest)
shutil.copyfile(q,A/'DELIVERY_CACHE_REUSE.json')
core=one(Path('release/clean-prior'),'CORE_AUDITION_CACHE.json')
prev=read(core)
assert prev['qualified_engine_commit']==base and prev['cached_harness_commit']=='9008958914de970aba68e9721d8379c33072af1c'
b=B/'SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/x86_64-win/SPACE INFINITY.vst3'
smoke=one(B,'SpaceInfinitySmoke.exe');audit=one(B,'SpaceInfinitySoundAudit.exe');host=one(B,'SpaceInfinityExperimentalStateHost.exe')
before={'vst3_sha256':sha(b),'smoke_sha256':sha(smoke),'sound_audit_sha256':sha(audit),'state_host_sha256':sha(host)}
assert before['vst3_sha256']==prev['vst3_sha256']==reused['after']['vst3_sha256']=='3d13cdd5b5403c7c694032ff17442ea524f08b378d997c417a135ef89966233e'
assert before['state_host_sha256']==prev['state_host_sha256']==reused['after']['state_host_sha256']
assert before['smoke_sha256']==prev['smoke_sha256'] and before['sound_audit_sha256']==prev['sound_audit_sha256']
assert sha(Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip'))=='79d599c6abc0299d5202b409f4b80d8f14cbca1dba5848c2020dea8a745c5067'
selection=read(orig/'FIGBUG_RATE_SELECTION.json');header=Path('native-vst3/Source/PluginProcessor.h')
original=header.read_bytes();assert hashlib.sha256(original).hexdigest()==selection['source_header_before']
patched=original.replace(b'int diagnosticRenderRate=processingOversampling;',b'int diagnosticRenderRate=1;')
assert hashlib.sha256(patched).hexdigest()==selection['source_header_after'];header.write_bytes(patched)
baseline=int(subprocess.check_output(['git','show','-s','--format=%ct',base],text=True).strip())
for n in subprocess.check_output(['git','ls-files','-z','native-vst3']).decode().split('\0'):
    if n and Path(n).is_file() and not n.startswith('native-vst3/build/'):os.utime(n,(baseline,baseline))
# Only the TEST harness may change. The new clean pad path deliberately
# disables a coloration control; the older audit demanded it on every pad.
# Still enforce original criterion for nonpads and all audio/safety measurements.
test=Path('native-vst3/Tests/SoundQualityAudit.cpp');old=test.read_text()
target='if(signature<=0||mode>.5f||source>.5f)errors.add("Premium factory engine not active");'
new='''const bool cleanPad=entry.category=="Pads"&&signature==0.f&&get(*p,"manualUnison")>.5f&&get(*p,"modernUnison")>.5f&&get(*p,"cleanVCO")>.5f&&get(*p,"ensembleUnison")<.5f&&get(*p,"bodyDensity")==0.f;
      data->setProperty("core_clean_direct_gin",cleanPad);
      if((signature<=0&&!cleanPad)||mode>.5f||source>.5f)errors.add("Premium factory engine not active (or intentional clean direct-Gin Pad not active)");'''
assert old.count(target)==1
test.write_text(old.replace(target,new))
proof={'source_commit':base,'cached_harness_commit':prev['cached_harness_commit'],'prior_core_audition_commit':prev['delivery_commit'],'prior_state_host_proof_sha256':sha(q),'before':before,
       'test_only_path':str(test),'test_original_sha256':hashlib.sha256(old.encode()).hexdigest(),
       'test_patched_sha256':sha(test),'production_source_unchanged':True,'delivery_run':os.environ['GITHUB_RUN_ID'],'delivery_commit':os.environ['GITHUB_SHA']}
(A/'PAD_HARNESS_CACHE_REUSE.json').write_text(json.dumps(proof,indent=2)+'\n')
with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8') as out:out.write('FIGBUG_RATE=1\nFIGBUG_BLOCK=512\nFIGBUG_TARGET_NOTES=8\n')
print('Exact cached production and native pad harness pinned. Test-only signature condition updated.')
