"""Create an installer-only delivery copy only when the verified full ZIP is too large.
The verified installer and rollback installer bytes are never changed.
"""
import hashlib, json, os, pathlib, shutil, sys, zipfile

source=pathlib.Path(sys.argv[1]); dest=source.with_name('Space-Infinity-0.9.28-Windows-x64-FigBug-8Voice-Installer-Test.zip')
if source.stat().st_size <= 512*1024*1024:
    print('FULL ZIP WITHIN DELIVERY LIMIT',source,source.stat().st_size,flush=True)
    sys.exit(0)
omitted='Windows/SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip'
def sha_file(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def sha_member(z,name):
    with z.open(name) as f:return hashlib.file_digest(f,'sha256').hexdigest()
with zipfile.ZipFile(source) as original,zipfile.ZipFile(dest.with_suffix('.partial'),'w',compression=zipfile.ZIP_STORED,allowZip64=True) as new:
    assert original.testzip() is None
    p=json.loads(original.read('Provenance.json'));assert p['private_test'] and p['basic_eight_voice_pad_test_passed'] and p['misses']==0
    assert omitted in original.namelist()
    checks={}
    for name in original.namelist():
        if name in (omitted,'READ ME FIRST.txt','SHA256SUMS.txt'):continue
        with original.open(name) as src,new.open(name,'w',force_zip64=True) as dst:shutil.copyfileobj(src,dst,1024*1024)
        checks[name]=sha_member(original,name)
    readme=original.read('READ ME FIRST.txt')+b'\nDELIVERY COPY: This smaller ZIP contains the identical tested Windows setup, verified rollback setup, manual, notices and all reports. The duplicate portable VST3 ZIP is omitted for file size. The original full-archive manifest and provenance are retained in Reports and Provenance.json.\n'
    original_sums=original.read('SHA256SUMS.txt')
    delivery=json.dumps({'original_full_zip':source.name,'original_full_sha256':sha_file(source),'omitted_duplicate_portable':omitted,'omitted_portable_sha256':p['portable_sha256'],'commit':p['commit'],'workflow_run':p['workflow_run']},indent=2).encode()
    for name,data in [('READ ME FIRST.txt',readme),('Reports/Full-Archive-SHA256SUMS.txt',original_sums),('Delivery-Provenance.json',delivery)]:
        new.writestr(name,data);checks[name]=hashlib.sha256(data).hexdigest()
    new.writestr('SHA256SUMS.txt',''.join(f'{h}  {n}\n' for n,h in checks.items()))
temp=dest.with_suffix('.partial')
with zipfile.ZipFile(temp) as z:
    assert z.testzip() is None and set(z.namelist())==set(checks)|{'SHA256SUMS.txt'}
    for name,h in checks.items():assert sha_member(z,name)==h,name
    assert checks['Windows/SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe']==p['setup_sha256']
    assert checks['Rollback/SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe']==p['rollback_setup_sha256']
temp.replace(dest)
print(json.dumps({'file':str(dest),'bytes':dest.stat().st_size,'sha256':sha_file(dest),'members':len(checks)},indent=2))
print('VERIFIED FIGBUG COMPACT ZIP',dest,dest.stat().st_size,sha_file(dest),flush=True)

if 'GITHUB_ENV' in os.environ:
    with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8') as f:f.write('FIGBUG_COMPACT=1\n')
