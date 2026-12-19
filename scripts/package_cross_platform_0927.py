"""Require native Windows and Mac artifacts from the same run and bank."""
from pathlib import Path
import hashlib,json,os,plistlib,re,struct,sys,zipfile
R=Path('release');V='0.9.27';B=R/'input/Factory.zip'
def sha(p):
    with open(p,'rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def check_bank(p):
    with zipfile.ZipFile(p) as z:
        assert z.testzip() is None
        m=json.loads(z.read('Bank.json'));assert m['minimum_version']==V and len(m['presets'])==119
        assert len({r['name'] for r in m['presets']})==119
        for r in m['presets']:assert hashlib.sha256(z.read(r['file'])).hexdigest()==r['sha256']
def pe(h,x64=False):
    assert h[:2]==b'MZ';i=struct.unpack_from('<I',h,0x3c)[0]
    assert h[i:i+4]==b'PE\0\0'
    if x64:assert struct.unpack_from('<H',h,i+4)[0]==0x8664
def portable(p,platform):
    with zipfile.ZipFile(p) as z:
        assert z.testzip() is None
        base='SPACE INFINITY.vst3/Contents/'
        assert hashlib.sha256(z.read(base+'Resources/Space-Infinity-Factory-Batch.zip')).hexdigest()==sha(B)
        for n in ('ATTRIBUTION.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','DIGITAL_PIANO_PROVENANCE.json','FLUTE_PROVENANCE.json'):
            assert base+'Resources/Licenses/'+n in z.namelist()
        if platform=='windows':
            with z.open(base+'x86_64-win/SPACE INFINITY.vst3') as f:pe(f.read(4096),True)
            txt=z.read(base+'Resources/moduleinfo.json').decode('utf-8-sig')
            m=json.loads(re.sub(r'("(?:\\.|[^"\\])*")|,\s*(?=[}\]])',lambda m:m.group(1) or '',txt))
            assert m['Name']=='SPACE INFINITY' and m['Version']==V and m['Classes'] and all(c['Version']==V for c in m['Classes'])
        else:
            pinfo=plistlib.loads(z.read(base+'Info.plist'));assert pinfo['CFBundleShortVersionString']==V
            with z.open(base+'MacOS/'+pinfo['CFBundleExecutable']) as f:
                h=f.read(4096)
            magic,n=struct.unpack_from('>II',h)
            assert magic in (0xcafebabe,0xcafebabf) and n==2,(magic,n)
            cpus={struct.unpack_from('>I',h,8+i*(20 if magic==0xcafebabe else 32))[0] for i in range(n)}
            assert cpus=={0x01000007,0x0100000c},cpus
def files(platform):
    d=R/platform
    prefix='SPACE_INFINITY_'+V+('_Windows_x64' if platform=='windows' else '_macOS_Universal')
    return d/(prefix+'_Setup.'+('exe' if platform=='windows' else 'pkg')),d/(prefix+'_VST3.zip')
def check_native_results(native):
    # CTest uses either success-summary spelling, depending on its version.
    # Require every distinct test to pass as well as the exact success summary.
    summary=[line for line in native.splitlines() if re.fullmatch(r'\s*100% tests passed(?:, 0 tests failed)? out of 55\s*',line)]
    assert len(summary)==1,native[-2000:]
    rows=[m.groups() for line in native.splitlines() if (m:=re.fullmatch(r'\s*(\d+)/55\s+Test\s+#\s*(\d+):\s+(\S+)\s+\.+\s+Passed\s+\d+(?:\.\d+)?\s+sec\s*',line))]
    expected=set(range(1,56))
    assert len(rows)==55 and {int(x[0]) for x in rows}==expected and {int(x[1]) for x in rows}==expected and len({x[2] for x in rows})==55,(len(rows),native[-2000:])
def gate(platform):
    setup,port=files(platform)
    with setup.open('rb') as f:
        if platform=='windows':pe(f.read(4096))
        else:assert f.read(4)==b'xar!'
    portable(port,platform)
    audit=R/platform/'audit'
    native=(audit/'NATIVE_TESTS.txt').read_text(encoding='utf-8-sig',errors='replace')
    check_native_results(native)
    factory=json.loads((audit/'collection-premium-dry_1.json').read_text())
    with zipfile.ZipFile(B) as z:hashes={r['name']:r['sha256'] for r in json.loads(z.read('Bank.json'))['presets']}
    assert len(factory)==119 and {r['name'] for r in factory}==set(hashes)
    assert all(r['passed'] and r['metrics']['native_input_sha256']==hashes[r['name']] for r in factory)
    assert (audit/'INSTALLER_TESTS.txt').stat().st_size>0
    if platform=='windows':
        d=json.loads((audit/'Design-QA-Summary.json').read_text())
        assert d['source_commit']==os.environ['GITHUB_SHA'] and d['workflow_run']==os.environ['GITHUB_RUN_ID']
        assert not d['issues'] and d['macro_positions']==2975 and d['calibration_cases']==73 and d['cpu_matrix_cases']==252
        p=json.loads((audit/'Three-Pass-Audit-Summary.json').read_text())
        assert len(p['passes'])==4 and all(x['native_presets_passed']==119 for x in p['passes'])
    return {'platform':platform,'commit':os.environ['GITHUB_SHA'],'workflow_run':os.environ['GITHUB_RUN_ID'],'factory_sha256':sha(B),'setup_sha256':sha(setup),'portable_sha256':sha(port),'native_ctest_passed':55,'native_factory_passed':119}
check_bank(B)
if len(sys.argv)>1:
    platform=sys.argv[1];assert platform in ('windows','macos')
    evidence=gate(platform)
    (R/platform/'Provenance.json').write_text(json.dumps(evidence,indent=2))
    print(evidence);sys.exit()
entries={}
for platform in ('windows','macos'):
    proof=gate(platform)
    assert proof==json.loads((R/platform/'Provenance.json').read_text())
    for p in (R/platform).rglob('*'):
        if p.is_file():entries[platform+'/'+p.relative_to(R/platform).as_posix()]=p
entries['Factory/Space-Infinity-Factory-Batch.zip']=B
for p in (R/'listening').glob('*.wav'):entries['Listening comparisons/'+p.name]=p
assert len(list((R/'listening').glob('*.wav')))==42
for p in (R/'input/qa/Audition-MIDI').glob('*.mid'):entries['Audition MIDI/'+p.name]=p
for n in ('Space-Infinity-0.9.27-User-Manual.pdf','Three-Pass-Research-0927.md','Voice-Extensions-0926.md','Factory-Design-0925.md'):
    p=Path('docs')/n;entries['Documentation/'+n]=p
readme=f"""SPACE INFINITY {V} — WINDOWS + MAC — PRIVATE TEST RELEASE
Close all DAWs before installing. Read the PDF manual first.
Windows: use the Windows x64 .exe installer or the portable VST3 bundle.
macOS: use the universal .pkg or portable VST3; ad-hoc signed, package unsigned and not notarized. Do not disable security protections. Both Mach-O slices verified; native tests ran only on the hosted runner's architecture.
Factory: 119 originals, three sequential refinement passes, same exact bank on both platforms. Existing user presets should not be overwritten; back them up first.
Actual verification reports are in each platform folder. Automated metrics cannot establish subjective sound quality, and FL Studio playback/CPU is untested.
Source commit {os.environ['GITHUB_SHA']}; Actions run {os.environ['GITHUB_RUN_ID']}.
"""
output=R/f'Space-Infinity-{V}-Windows-Mac-Complete.zip'
checks=''.join(f'{sha(p)}  {n}\n' for n,p in entries.items())
with zipfile.ZipFile(output,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True) as z:
    for n,p in entries.items():z.write(p,n)
    z.writestr('READ ME FIRST.txt',readme);z.writestr('SHA256SUMS.txt',checks)
with zipfile.ZipFile(output) as z:
    assert z.testzip() is None and all(n in z.namelist() for n in entries)
print(f'Complete ZIP: {output}, SHA256 {sha(output)}')
