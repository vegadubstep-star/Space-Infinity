"""Package verified final native bank and real Windows control build, including exact warm rollback."""
import hashlib,json,os,pathlib,struct,zipfile
R=pathlib.Path('release');A=R/'audit';P=R/'trance93'
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def data_sha(b):return hashlib.sha256(b).hexdigest()
def one(root,n):
    q=list(root.rglob(n));assert len(q)==1,(root,n,q);return q[0]
def log(p):
    data=p.read_bytes()
    return data.decode('utf-16') if data[:2] in (b'\xff\xfe',b'\xfe\xff') else data.decode('utf-8-sig')
def pe(p):
    with p.open('rb') as f:
        assert f.read(2)==b'MZ';f.seek(0x3c);f.seek(struct.unpack('<I',f.read(4))[0]);assert f.read(4)==b'PE\0\0'
proof=read(P/'MIGRATION.json');ctrl=read(one(R/'qualified-controls','CONTROL_BUILD_PROOF.json'))
assert proof['changed_nonpads']==93 and proof['untouched_pads']==26
assert sha(P/'Space-Infinity-Factory-Batch.zip')==proof['refreshed_archive_sha256']
assert len(read(P/'ALL_119_AUDIO.json'))==119 and all(x['passed'] for x in read(P/'ALL_119_AUDIO.json'))
assert 'CONTROL SCALING PASS' in log(one(R/'qualified-controls','CONTROL_SCALING.txt'))
assert '100% tests passed, 0 tests failed out of 109' in log(A/'NATIVE_TESTS.txt')
s=log(A/'MIGRATION_AND_PAD_STRESS.txt')
assert 'TRANCE93_MIGRATION_PASS old=119 replaced=93 backups=93 unchanged=26' in s
assert 'PAD_BANK_RESULT cases=52 failures=0' in s
assert 'ACTUAL OLD -> NEW -> OLD INSTALL, STATE AND OWNER DATA ROLLBACK PASS' in log(A/'ROLLBACK_TESTS.txt')
assert 'ACTUAL WARM 0.9.28 -> TRANCE 0.9.28 -> WARM 0.9.28 INSTALL, FACTORY RESOURCE AND STATE ROLLBACK PASS' in log(A/'WARM_UPGRADE_TESTS.txt')
rb=read(A/'EXPERIMENTAL_ROLLBACK.json');assert all(rb[x] for x in ('state_roundtrip','owner_preserved','fresh_upgrade_remove','old_state_control'))
assert rb['new_binary_sha256'].lower()==ctrl['new_vst3_sha256']
setup=R/'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe'
portable=R/'SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip'
old=R/'rollback-warm/SPACE_INFINITY_0.9.28_Windows_x64_Warm_Core_Rollback.exe'
oldProof=R/'rollback-warm/Warm-Core-Provenance.json'
assert sha(old)==read(oldProof)['setup_sha256'];pe(setup);pe(old)
root='SPACE INFINITY.vst3/Contents/'
with zipfile.ZipFile(portable) as z:
    assert z.testzip() is None
    assert data_sha(z.read(root+'x86_64-win/SPACE INFINITY.vst3'))==ctrl['new_vst3_sha256']
    assert data_sha(z.read(root+'Resources/Space-Infinity-Factory-Batch.zip'))==proof['refreshed_archive_sha256']
    for n in ('FIGBUG-GIN-BSD-3-CLAUSE.txt','FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt','FIGBUG-SOURCE-NOTICE.md'):assert z.read(root+'Resources/Licenses/'+n)
files={}
def add(p,n):
    assert p.exists(),p;files[n]=p
add(setup,'Windows/'+setup.name);add(old,'Rollback/'+old.name);add(oldProof,'Rollback/'+oldProof.name)
add(P/'Space-Infinity-Factory-Batch.zip','Factory/Space-Infinity-Factory-Batch.zip')
manuals=[p for p in pathlib.Path('docs').rglob('*.pdf') if 'manual' in p.name.lower() and 'infinity' in p.name.lower()]
assert manuals
manual=sorted(manuals,key=lambda p:(not '0.9.27' in p.name,len(str(p))))[0]
add(manual,'Documentation/'+manual.name)
add(pathlib.Path('docs/Trance93-Controls-and-Sound-Design.md'),'Documentation/Trance-Sound-Design-and-Control-Scaling.md')
for p in (pathlib.Path('native-vst3/build/SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/Resources/Licenses')).iterdir():
    if p.is_file():add(p,'Licenses/'+p.name)
for n in ('MIGRATION.json','NEW_93_AUDIO.json','ALL_119_AUDIO.json','QUALIFIED_LEVELS.json','MACRO_PREVIEW.json'):
    add(P/n,'Reports/'+n)
for n in ('NATIVE_TESTS.txt','MIGRATION_AND_PAD_STRESS.txt','INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt','WARM_UPGRADE_TESTS.txt','EXPERIMENTAL_ROLLBACK.json'):
    add(A/n,'Reports/'+n)
for n in ('CONTROL_SCALING.txt','CONTROL_REGRESSIONS.txt','CONTROL_BUILD_PROOF.json'):
    add(one(R/'qualified-controls',n),'Reports/'+n)
prov=dict(private_test=True,release_qualified=False,delivery_run=os.environ['GITHUB_RUN_ID'],delivery_commit=os.environ['GITHUB_SHA'],
    control_run=ctrl['new_control_run'],full_regression_run='52084285096',calibrated_native_run=os.environ['TRANCE93_CAL_RUN'],native_tests=109,pad_stress_cases=52,
    vst3_sha256=ctrl['new_vst3_sha256'],bank_sha256=proof['refreshed_archive_sha256'],setup_sha256=sha(setup),
    rollback_setup_sha256=sha(old),portable_sha256=sha(portable),factory_count=119,replaced_nonpads=93,unchanged_pads=26,
    native_auditions=93,native_pad_states_byte_identical=26,representative_macro_auditions=16,platform='Windows x64')
readme="""SPACE INFINITY 0.9.28 — ORIGINAL TRANCE + CONTROL SCALING (PRIVATE WINDOWS x64 TEST)
The previously updated 26 warm pads remain byte-identical. All other 93 factory voices are
new original preset states, including pluck-to-lead macros, uplifting and hard trance leads,
rolling mid-bass, clean offbeat sub, acid, stabs and arps. No commercial songs or presets were
recreated. Final native level matching uses measured register/chord headroom.
The same direct Gin DSP and Infinity ZDF/Melt are retained. Only front-panel control curves
and the extended envelope travel correction change the instrument binary. Existing automation
and physical values are preserved. The actual native installation and warm same-version
rollback were verified on Windows with an independent VST3 host.
Close your DAW, back up projects and personal preset folders, then run Windows Setup. VST3
still identifies itself as 0.9.28 for project compatibility; this ZIP is the later Trance edition.
The previous 0.9.28 Warm Core installer in Rollback restores that VST3 and its resource bank.
Custom/edited presets are preserved by the preset migration. Prior released sound states are
backed up; rolling back the binary does not forcibly overwrite your personal preset files.
Start with 512 samples, check ordinary FL Studio sessions and report real-world overload or
tonal issues before commercial release. No Mac executable is included or verified here.
This is a private test: objective audio and CPU checks do not guarantee subjective sound quality.
The old manual covers the unchanged workflow; the included control and sound design addendum
documents this update. The duplicate portable VST3 is intentionally not included to keep size down.
"""
dest=R/'Space-Infinity-0.9.28-Windows-x64-Trance-Controls-Test.zip'
sums={}
with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for n,p in files.items():z.write(p,n);sums[n]=sha(p)
    for n,v in {'README.txt':readme.encode(),'Provenance.json':(json.dumps(prov,indent=2)+'\n').encode()}.items():z.writestr(n,v);sums[n]=data_sha(v)
    z.writestr('SHA256SUMS.txt',''.join(f'{h}  {n}\n' for n,h in sorted(sums.items())))
with zipfile.ZipFile(dest) as z:
    assert z.testzip() is None and len(z.namelist())==len(sums)+1 and len(set(z.namelist()))==len(z.namelist())
    assert all(data_sha(z.read(n))==h for n,h in sums.items())
assert dest.stat().st_size<512*1024*1024
print('VERIFIED COMPLETE PRIVATE WINDOWS TRANCE ZIP',dest,dest.stat().st_size,sha(dest))
