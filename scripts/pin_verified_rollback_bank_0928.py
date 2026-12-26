"""Pin experimental native factory input to the actual verified 0.9.27 release bank.
The regenerated bank had all 119 identical audited state SHA256s yet a different
ZIP container hash. Do not waive the installer/rollback equality check.
"""
from pathlib import Path
import hashlib,io,json,zipfile
root=Path('release/rollback0927')
def one(name):
    a=list(root.rglob(name));assert len(a)==1,(name,a);return a[0]
def sha(data):return hashlib.sha256(data).hexdigest()
def file_sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
proof=json.loads(one('Provenance.json').read_text(encoding='utf-8-sig'))
assert proof['commit']=='ebf805e2f38e2148f35be90212158c2ee6ec4cd8' and str(proof['workflow_run'])=='50499417813' and proof['platform']=='windows'
assert proof['native_ctest_passed']==55 and proof['native_factory_passed']==119
old_port=one('SPACE_INFINITY_0.9.27_Windows_x64_VST3.zip')
old_setup=one('SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe')
assert file_sha(old_port)==proof['portable_sha256']=='e8dde014026c12d405e15b16766a54f9bab05e2fd5ad0e994cb989f2c0d0c0a2'
assert file_sha(old_setup)==proof['setup_sha256']=='bacd8514f17fdc2540f82660643f41a73b29c632356316b0fd1f39f0e24f9880'
with zipfile.ZipFile(old_port) as z:
    assert z.testzip() is None
    original=z.read('SPACE INFINITY.vst3/Contents/Resources/Space-Infinity-Factory-Batch.zip')
assert sha(original)==proof['factory_sha256']=='79d599c6abc0299d5202b409f4b80d8f14cbca1dba5848c2020dea8a745c5067'
bank=Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip')
generated=bank.read_bytes()
def inventory(z):
    assert z.testzip() is None
    names=z.namelist();assert len(names)==len(set(names))
    m=json.loads(z.read('Bank.json'))
    assert m['minimum_version']=='0.9.27' and len(m['presets'])==119
    assert len({r['name'] for r in m['presets']})==119 and len({r['id'] for r in m['presets']})==119
    for r in m['presets']:assert sha(z.read(r['file']))==r['sha256']
    return m,{x:sha(z.read(x)) for x in names}
with zipfile.ZipFile(io.BytesIO(original)) as a,zipfile.ZipFile(io.BytesIO(generated)) as b:
    old,old_members=inventory(a);new,new_members=inventory(b)
    # Verify identical actual state contents, stable preset IDs/paths/names, and hashes.
    assert {(r['id'],r['file'],r['name'],r['sha256']) for r in old['presets']}=={(r['id'],r['file'],r['name'],r['sha256']) for r in new['presets']}
    assert all(a.read(r['file'])==b.read(r['file']) for r in old['presets'])
    details=dict(old_archive_sha256=sha(original),generated_archive_sha256=sha(generated),same_state_bytes=119,
      manifest_equal=old==new,old_members=len(old_members),generated_members=len(new_members),
      differing_member_hashes=sorted(k for k in set(old_members)|set(new_members) if old_members.get(k)!=new_members.get(k)),
      source='Actual verified 0.9.27 Windows portable from run 50499417813',old_manifest_sha256=old_members['Bank.json'],generated_manifest_sha256=new_members['Bank.json'])
# Original release archive is authoritative even if generated documentation or
# compression differed. Use these exact bytes for native test inputs AND packaging.
bank.write_bytes(original)
assert file_sha(bank)==proof['factory_sha256']
details['pinned_archive_sha256']=file_sha(bank)
out=Path('release/audit');out.mkdir(parents=True,exist_ok=True)
(out/'EXPERIMENTAL_FACTORY_PIN.json').write_text(json.dumps(details,indent=2)+'\n')
print(json.dumps(details,indent=2))
