"""Assemble one private test-delivery ZIP from fresh 0.9.25 Windows artifacts."""
from pathlib import Path
import hashlib, json, os, struct, zipfile, re, io
root=Path(__file__).resolve().parent.parent
release=root/'release'
project=(root/'native-vst3/CMakeLists.txt').read_text()
version=re.search(r'project\(SpaceInfinity VERSION (\d+\.\d+\.\d+)',project).group(1)
assert version=='0.9.25', f'Incorrect version: {version}'
prefix=f'SPACE_INFINITY_{version}_Windows_x64'
setup=release/f'{prefix}_Setup.exe'
portable=release/f'{prefix}_VST3.zip'
bank=root/'native-vst3/Presets/Space-Infinity-Factory-Batch.zip'
output=release/f'Space-Infinity-{version}-Windows-x64-Complete.zip'
def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def pe(data, x64=False):
    assert data[:2]==b'MZ', 'Missing Windows PE header'
    at=struct.unpack_from('<I',data,0x3c)[0]
    assert data[at:at+4]==b'PE\0\0','Invalid PE signature'
    if x64:assert struct.unpack_from('<H',data,at+4)[0]==0x8664,'VST3 is not x64'
with setup.open('rb') as f:pe(f.read(4096))
with zipfile.ZipFile(bank) as z:
    manifest=json.loads(z.read('Bank.json'))
    assert manifest['minimum_version']==version and len(manifest['presets'])==119
    for row in manifest['presets']:
        assert hashlib.sha256(z.read(row['file'])).hexdigest()==row['sha256']
    assert z.testzip() is None
with zipfile.ZipFile(portable) as z:
    assert z.testzip() is None
    base='SPACE INFINITY.vst3/Contents/'
    with z.open(base+'x86_64-win/SPACE INFINITY.vst3') as mod:pe(mod.read(4096),True)
    # The SDK's moduleinfo writer emits trailing commas (also accepted by
    # PowerShell ConvertFrom-Json). Strip only commas outside JSON strings.
    manifest_text=z.read(base+'Resources/moduleinfo.json').decode('utf-8-sig')
    manifest_text=re.sub(r'("(?:\\.|[^"\\])*")|,\s*(?=[}\]])',
                         lambda m:m.group(1) or '',manifest_text)
    moduleinfo=json.loads(manifest_text)
    assert moduleinfo['Name']=='SPACE INFINITY' and moduleinfo['Version']==version
    assert moduleinfo['Classes'] and all(c['Version']==version for c in moduleinfo['Classes'])
    assert hashlib.sha256(z.read(base+'Resources/Space-Infinity-Factory-Batch.zip')).hexdigest()==sha(bank),'Factory bank differs from source'
    for credit in ('ATTRIBUTION.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','DIGITAL_PIANO_PROVENANCE.json','FLUTE_PROVENANCE.json'):
        assert base+'Resources/Licenses/'+credit in z.namelist()
statuses={name:os.environ.get(name,'not run') for name in ('NATIVE_TESTS','INSTALLER_TESTS','FACTORY_AUDIO_AUDIT','DESIGN_QA')}
assert all(x=='success' for x in statuses.values()), statuses
commit=os.environ.get('GITHUB_SHA','local')
readme=f"""SPACE INFINITY {version} — WINDOWS x64 — TEST BUILD
Orbital Trance / Orbital Audio

INSTALL
1. Close FL Studio and any other hosts using Infinity.
2. Extract this entire ZIP into a folder. Run {setup.name}.
3. In FL Studio, open Options > Manage plugins and scan for new/updated VST3s.
   The setup installs in the standard 64-bit VST3 location.
4. Load Infinity and open BANK. 119 upgraded factory patches are included.
   The separate bank has the same bytes as the installed factory resource.
   Only import it manually if needed. Existing user edits and projects should be retained.
5. For manual installation instead, extract {portable.name} and copy the entire
   SPACE INFINITY.vst3 folder (not just the internal binary) into
   C:\\Program Files\\Common Files\\VST3. Close the DAW first.

CONTENTS
- Fresh Windows x64 VST3 portable bundle and branded Setup.
- Premium 119-preset factory bank with 9 original audition MIDI files and embedded validation.
- Premium engine technical notes and native build/test reports where available.
- SHA256SUMS.txt for installer, VST3 archive, and factory bank.

119 individually authored candidate A recipes, including 26 distinct pads,
with candidate B and original-state backup supplied for comparison.
The accompanying QA archive contains actual audio and original test MIDI. Original factory IDs and migration history retained. This is a preview/test release,
not a promise of track-ready audio or a particular FL Studio CPU percentage.
Native test result: {statuses['NATIVE_TESTS']}
Installer tests: {statuses['INSTALLER_TESTS']}
Factory dry audio audit: {statuses['FACTORY_AUDIO_AUDIT']}
Design QA: {statuses['DESIGN_QA']}
Source commit: {commit}
Real FL Studio playback / CPU and subjective listening remain to be confirmed.
"""
entries={setup.name:setup,portable.name:portable,'Space-Infinity-Factory-Batch.zip':bank,
         'Documentation/PremiumFactoryValidation.md':root/'native-vst3/Tests/PremiumFactoryValidation.md'}
entries['Documentation/Factory-Design-0925.md']=root/'docs/Factory-Design-0925.md'
entries['Backup/Factory-0924-Original.zip']=release/'qa/Factory-0924-Original.zip'
entries['Alternate/Factory-0925-Alternative.zip']=release/'qa/Factory-0925-Alternative.zip'
for path in (release/'qa'/'Audition-MIDI').glob('*.mid'):entries['Audition-MIDI/'+path.name]=path
audits=release/'audit'
if audits.is_dir():
    for path in audits.rglob('*'):
        if path.is_file():entries['Validation/'+path.relative_to(audits).as_posix()]=path
checks=''.join(f'{sha(entries[n])}  {n}\n' for n in (setup.name,portable.name,'Space-Infinity-Factory-Batch.zip'))
with zipfile.ZipFile(output,'w',compression=zipfile.ZIP_STORED,allowZip64=True) as z:
    for name,path in entries.items():z.write(path,name)
    z.writestr('READ ME FIRST.txt',readme)
    z.writestr('SHA256SUMS.txt',checks)
    z.writestr('Validation/Build-Provenance.json',json.dumps({'source_commit':commit,'workflow_run':os.environ.get('GITHUB_RUN_ID','local'),'version':version,'factory_preset_count':119,'validation_status':statuses},indent=2))
with zipfile.ZipFile(output) as z:
    assert z.testzip() is None
    assert all(x in z.namelist() for x in entries)
print(f'Created {output.name}; {output.stat().st_size:,} bytes; SHA256 {sha(output)}')

