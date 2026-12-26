"""Only invoked after actual native, installer and old/new state rollback checks."""
from pathlib import Path
import hashlib,json,os,re,struct,zipfile
R=Path('release');A=R/'audit';P=R/'native-edge-quality/pad-frame-bank'
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def singleton(root,pattern):
    a=list(root.rglob(pattern));assert len(a)==1,a;return a[0]
def pe(b, x64=False):
    assert b[:2]==b'MZ'; pos=struct.unpack_from('<I',b,0x3c)[0]
    assert b[pos:pos+4]==b'PE\0\0'
    if x64:assert struct.unpack_from('<H',b,pos+4)[0]==0x8664
setup=R/'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe'
port=R/'SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip'
old=singleton(R/'rollback0927','SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe')
oldProof=singleton(R/'rollback0927','Provenance.json')
proof=read(oldProof);rollback=read(A/'EXPERIMENTAL_ROLLBACK.json')
assert rollback['state_roundtrip'] and rollback['owner_preserved'] and rollback['fresh_upgrade_remove']
assert proof['setup_sha256']==sha(old)==rollback['old_setup_sha256']
assert proof['commit']=='ebf805e2f38e2148f35be90212158c2ee6ec4cd8'
pin=read(A/'EXPERIMENTAL_FACTORY_PIN.json')
assert pin['same_state_bytes']==119 and pin['pinned_archive_sha256']==proof['factory_sha256']
for p in (setup,old):
    with p.open('rb') as f:pe(f.read(4096))
bank=Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip')
with zipfile.ZipFile(bank) as z:
    assert z.testzip() is None
    manifest=json.loads(z.read('Bank.json'))
    assert manifest['minimum_version']=='0.9.27' and len(manifest['presets'])==119
    assert len({x['name'] for x in manifest['presets']})==119
    for x in manifest['presets']:assert hashlib.sha256(z.read(x['file'])).hexdigest()==x['sha256']
with zipfile.ZipFile(port) as z:
    assert z.testzip() is None
    base='SPACE INFINITY.vst3/Contents/'
    b=z.read(base+'x86_64-win/SPACE INFINITY.vst3')
    pe(b,True);assert hashlib.sha256(b).hexdigest()==rollback['new_binary_sha256'].lower()
    assert hashlib.sha256(z.read(base+'Resources/Space-Infinity-Factory-Batch.zip')).hexdigest()==sha(bank)==proof['factory_sha256']
    for name in ('ATTRIBUTION.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','DIGITAL_PIANO_PROVENANCE.json','FLUTE_PROVENANCE.json'):
        assert base+'Resources/Licenses/'+name in z.namelist()
    module=z.read(base+'Resources/moduleinfo.json').decode('utf-8-sig')
    assert re.search(r'"Version"\s*:\s*"0\.9\.28"',module)
native=(A/'NATIVE_TESTS.txt').read_text(encoding='utf-8-sig',errors='replace')
assert re.search(r'100% tests passed(?:, 0 tests failed)? out of 108',native),native[-1000:]
factory=read(A/'collection-premium-dry_1.json')
assert len(factory)==119 and all(x['passed'] for x in factory)
hashes={x['name']:x['sha256'] for x in manifest['presets']}
assert all(x['metrics']['native_input_sha256']==hashes[x['name']] for x in factory)
assert 'ACTUAL OLD -> NEW -> OLD INSTALL, STATE AND OWNER DATA ROLLBACK PASS' in (A/'ROLLBACK_TESTS.txt').read_text(encoding='utf-8-sig',errors='replace')
q=read(P/'report.json')
assert all(x['exact'] for x in q['parity']) and all(x['exact'] for x in q['prior_comparisons'])
assert q['coverage']['frame_groups']>0
cases=[x for x in q['summary'] if x['mode']==7 and x['group']=='full24-16-nomidi']
assert len(cases)==6
names=['First Light (44.1 kHz/128 dry held)','Open Water (48 kHz/128 dry sweep)','Analog Stratus (96 kHz/256 dry fast)','Afterimage Vault (48 kHz/256 dry sweep)','Wide Horizon (44.1 kHz/256 wet held)','Silk Foundry (96 kHz/128 wet fast)']
rows='\n'.join(f"{names[x['case']]}: mean {x['mean']:.3f} ms, p99.9 {x['p999']:.3f} ms, deadline {x['deadline']:.3f} ms, {x['misses']}/{x['callbacks']} full overlap callbacks missed." for x in cases)
notice=f"""SPACE INFINITY 0.9.28 — EXPERIMENTAL WINDOWS x64 FL STUDIO TEST
NOT a CPU-qualified beta or commercial release. Known CPU limits.
This private test was expressly requested despite unresolved CPU spikes.
Full 4x oversampling, dual 16-tap unison, full effects and release voices.
Serial guarded table/LOD/frame-bank route; no speculative worker engine,
rate reduction, adaptive release pressure budget, or replacement factory bank.
Actual measured six factory pad stress cases (3.2 s, 24 active including 16 releasing,
no MIDI callbacks at maximum overlap); not an entire tail or broad DAW test:
{rows}

Before installation: close all DAWs, save and BACK UP FL Studio project files,
user presets and samples. Use a copy of a project. Install the experimental
Windows .exe; it replaces the existing VST3 (same plugin class and product identity).
Restart FL Studio and rescan VST3. Begin at a larger audio buffer, test gradually;
if a project glitches, stop playback, save a copy and roll back. Do not use this
version for critical sessions or sell/distribute it as a completed product.
Rollback: close all DAWs; uninstall Infinity using Windows Apps; run included
RollBack 0.9.27 setup, reopen the backed-up project. Do not delete user preset
or sample folders. Actual 0.9.27 -> 0.9.28 -> 0.9.27 installed VST3 state and
owner-file markers were verified in a JUCE host; FL Studio project-file playback
and individual creative state combinations are NOT independently tested.
Original 119 factory states identical. 108 native regression tests and 119
factory audit passed; actual sound parity on this scoped stress, no subjective
listening guarantee. CPU spikes are NOT fixed. No macOS package in this ZIP.
The included 0.9.27 user manual describes the unchanged controls.
Source {os.environ['GITHUB_SHA']}; Windows run {os.environ['GITHUB_RUN_ID']}.
"""
out=R/'Space-Infinity-0.9.28-Windows-x64-EXPERIMENTAL-CPU-TEST.zip'
files={'Windows/SPACE_INFINITY_0.9.28_Windows_x64_EXPERIMENTAL_Setup.exe':setup,
       'Windows/SPACE_INFINITY_0.9.28_Windows_x64_EXPERIMENTAL_VST3.zip':port,
       'Rollback/SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe':old,
       'Rollback/0.9.27-Provenance.json':oldProof,
       'Documentation/Space-Infinity-0.9.27-User-Manual.pdf':Path('docs/Space-Infinity-0.9.27-User-Manual.pdf'),
       'Reports/Pad-CPU-Results.csv':P/'pooled-summary.csv',
       'Reports/Pad-Parity-and-Coverage.json':P/'report.json'}
for name in ['NATIVE_TESTS.txt','FACTORY_AUDIO_AUDIT.txt','collection-premium-dry_1.json','INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt','EXPERIMENTAL_ROLLBACK.json','EXPERIMENTAL_FACTORY_PIN.json']:
    files['Reports/'+name]=A/name
provenance={'commit':os.environ['GITHUB_SHA'],'workflow_run':os.environ['GITHUB_RUN_ID'],'experimental':True,'cpu_qualified':False,'native_tests':108,'factory_states':119,'factory_sha256':sha(bank),'setup_sha256':sha(setup),'portable_sha256':sha(port),'rollback_setup_sha256':sha(old),'full_overlap_misses':sum(x['misses'] for x in cases),'full_overlap_callbacks':sum(x['callbacks'] for x in cases)}
sums=''.join(f'{sha(p)}  {n}\n' for n,p in files.items())
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1,allowZip64=True) as z:
    for n,p in files.items():z.write(p,n)
    z.writestr('READ ME FIRST.txt',notice)
    z.writestr('SHA256SUMS.txt',sums)
    z.writestr('Provenance.json',json.dumps(provenance,indent=2))
with zipfile.ZipFile(out) as z:assert z.testzip() is None
print(notice);print('VERIFIED EXPERIMENTAL ZIP',out, out.stat().st_size,sha(out),flush=True)
