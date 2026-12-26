#!/usr/bin/env python3
"""Assemble the compact private test setup only after native pad and actual Windows install gates."""
import hashlib,io,json,os,pathlib,re,struct,zipfile
from review import analyze,file_sha
R=pathlib.Path('release');A=R/'audit';P=R/'pad-audit'
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def singleton(root,name):
    r=list(root.rglob(name));assert len(r)==1,(name,r);return r[0]
def sha(b):return hashlib.sha256(b).hexdigest()
def pe(b):
    assert b[:2]==b'MZ';at=struct.unpack_from('<I',b,0x3c)[0];assert b[at:at+4]==b'PE\0\0'
def add(p,n):assert p.exists(),p; files[n]=p
proof=read(P/'PAD_MIGRATION.json')
review=P/'PAD_QUALITY_REVIEW.json';analyze(P,review,True)
quality=read(review)
assert proof['changed_pad_states']==26 and proof['untouched_states']==93
rb=read(A/'EXPERIMENTAL_ROLLBACK.json')
assert all(rb[k] for k in ('state_roundtrip','owner_preserved','fresh_upgrade_remove','old_state_control'))
assert rb['new_binary_sha256'].lower()=='3d13cdd5b5403c7c694032ff17442ea524f08b378d997c417a135ef89966233e'
logs=(A/'ROLLBACK_TESTS.txt').read_text(encoding='utf-8-sig')
assert 'ACTUAL OLD -> OLD STATE CONTROL PASS' in logs and 'ACTUAL OLD -> NEW -> OLD INSTALL, STATE AND OWNER DATA ROLLBACK PASS' in logs
assert f"INSTALLED FACTORY BANK VERIFIED 0.9.28 {proof['refreshed_archive_sha256']}" in logs
assert f"INSTALLED FACTORY BANK VERIFIED 0.9.27 {proof['original_archive_sha256']}" in logs
assert 'EXACT VST3 STATE PREFLIGHT PASS' in (A/'STATE_PREFLIGHT.txt').read_text(encoding='utf-8-sig')
setup=R/'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe'
port=R/'SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip'
old=singleton(R/'rollback0927','SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe')
oldProof=singleton(R/'rollback0927','Provenance.json')
assert file_sha(old)=='bacd8514f17fdc2540f82660643f41a73b29c632356316b0fd1f39f0e24f9880'
for p in (setup,old):
    with p.open('rb') as f:pe(f.read(8192))
resources='SPACE INFINITY.vst3/Contents/Resources/'
native='SPACE INFINITY.vst3/Contents/x86_64-win/SPACE INFINITY.vst3'
with zipfile.ZipFile(port) as z:
    assert z.testzip() is None
    assert sha(z.read(native))==rb['new_binary_sha256'].lower()
    bank=z.read(resources+'Space-Infinity-Factory-Batch.zip')
    assert sha(bank)==proof['refreshed_archive_sha256'] and bank==(P/'Space-Infinity-Factory-Batch.zip').read_bytes()
    for n in ('FIGBUG-GIN-BSD-3-CLAUSE.txt','FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt','FIGBUG-SOURCE-NOTICE.md'):
        assert z.read(resources+'Licenses/'+n)
files={}
add(setup,'Windows/'+setup.name);add(old,'Rollback/'+old.name);add(oldProof,'Rollback/0.9.27-Provenance.json')
add(P/'Space-Infinity-Factory-Batch.zip','Factory/Space-Infinity-Factory-Batch.zip')
# Same original manual as previously verified, covers unchanged UI and controls.
manuals=list(pathlib.Path('docs').rglob('Space-Infinity-0.9.27-User-Manual.pdf'))+list(R.rglob('Space-Infinity-0.9.27-User-Manual.pdf'))
if len(manuals)==0:
    # Exact path used by prior delivery script: docs/Space-Infinity-User-Manual.pdf if exists.
    manuals=[p for p in pathlib.Path('docs').rglob('*.pdf') if 'manual' in p.name.lower() and 'infinity' in p.name.lower()]
assert manuals,manuals
manual=sorted(manuals,key=lambda p:(not '0.9.27' in p.name,len(str(p))))[0]
add(manual,'Documentation/'+manual.name)
add(pathlib.Path('docs/Trance-Pads-0928-Research.md'),'Documentation/Trance-Pad-Design-Research.md')
for n in ('FIGBUG-GIN-BSD-3-CLAUSE.txt','FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt','FIGBUG-SOURCE-NOTICE.md'):
    p=singleton(pathlib.Path('native-vst3/build/SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/Resources/Licenses'),n)
    add(p,'Licenses/'+n)
for n in ('PAD_MIGRATION.json','PAD_QUALITY_REVIEW.json','PAD_STRESS.txt','collection-premium-dry_1.json','ALL_119_AUDIO.txt','NATIVE_TESTS.txt','PAD_NATIVE_AUDIO.txt','REUSED_NONPAD_AUDIT.json'):
    add(P/n,'Reports/'+n)
for n in ('STATE_PREFLIGHT.txt','INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt','EXPERIMENTAL_ROLLBACK.json','DELIVERY_CACHE_REUSE.json','FIGBUG_INTEGRATED.txt','FIGBUG_INTEGRATED_REPEAT.txt','FIGBUG_RATE_SELECTION.json','PAD_HARNESS_CACHE_REUSE.json'):
    add(A/n,'Reports/'+('PREVIOUS_ENGINE_'+n if n.startswith('FIGBUG_') else n))
prov={'private_test':True,'release_qualified':False,'delivery_commit':os.environ['GITHUB_SHA'],'delivery_run':os.environ['GITHUB_RUN_ID'],
      'pad_qualification_commit':os.environ['PAD_QUALIFIED_COMMIT'],'pad_qualification_run':os.environ['PAD_QUALIFIED_RUN'],
      'qualified_production_source':'9361cbfcb6724017d7a9ffb4572fa943bdb6daf1','qualified_production_run':51999271597,
      'vst3_sha256':rb['new_binary_sha256'].lower(),'bank_sha256':proof['refreshed_archive_sha256'],'old_bank_sha256':proof['original_archive_sha256'],
      'setup_sha256':file_sha(setup),'rollback_setup_sha256':file_sha(old),'portable_sha256':file_sha(port),
      'native_audio_fresh_pads':26,'native_audio_reused_byte_identical_nonpads':93,'factory_count':119,'replaced_pads':26,'unchanged_nonpads':93,'pad_stress_cases':quality['stress_cases'],'buffer_samples':512,'sample_rate':48000,'midi_notes':8,'native_tests':109}
readme='''SPACE INFINITY 0.9.28 — WARM CORE TRANCE PADS WINDOWS x64 PRIVATE TEST
All 26 pads in the factory Pads category have been re-authored. The other 93
preset states are byte-identical to the verified previous bank. This pass
responds to Daniel's metallic/too-similar feedback: direct Gin equal-power
unison geometry instead of the centre-heavy Ensemble mode, zero Signature
and Body Density, no common low-mid scoop/air shelf, and individual sources,
contours and levels. PWM uses the existing Infinity warp path and analogue
ZDF and A/B Melt controls remain available. These are original pad designs,
not copies of any commercial sounds. The VST3 sound
engine binary is EXACTLY the previously qualified FigBug/Gin engine, including
Infinity's A/B Melt, analogue/ZDF filters, modulation and GUI.
Factory keys, names and parameter IDs are retained. Where the old factory
preset is unmodified, the plugin's existing migration backs it up and installs
the new version. User-edited factory presets and custom presets are not
overwritten. Old DAW project parameter states are preserved, not silently
revoiced. To retain an old factory sound, use the old project state or backup.
This is not a full commercial-release qualification. Native 48 kHz/512 samples,
up to 8 overlapping MIDI notes (two 4-note chords) and up to 8 unison taps on
each oscillator are the explicitly tested scope. Higher overlap and smaller
buffers were not qualified by the previous engine tests. No Mac build or
real FL Studio audition on your computer; subjective sound approval is yours.
Close your DAW, back up personal projects and preset folders, run the Windows
setup and rescan VST3. Begin testing at 512 or more samples. Use a copy of an
existing project. Included Factory ZIP is the identical bank in the installer;
ordinary updates automatically migrate shipped factory states. The rollback
setup restores the old VST3 and old resource bank; the library's migration
safety may retain newer local pad files; original factory sounds are backed up.
The duplicate portable VST3 is intentionally omitted to keep this test package
under the download size limit. Manual covers unchanged controls; research
notes and actual native and installation tests are included. The 26 changed
Pads were newly rendered and tested; the other 93 audio results are exact
previous native tests of byte-identical input states on the same DSP binary.
'''
dest=R/'Space-Infinity-0.9.28-Windows-x64-Warm-Core-Test.zip'
sums={}
with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for n,p in files.items():
        z.write(p,n);sums[n]=file_sha(p)
    for n,data in {'README.txt':readme.encode(),'Provenance.json':(json.dumps(prov,indent=2)+'\n').encode()}.items():
        z.writestr(n,data);sums[n]=sha(data)
    z.writestr('SHA256SUMS.txt',''.join(f'{h}  {n}\n' for n,h in sorted(sums.items())))
with zipfile.ZipFile(dest) as z:
    assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))==len(sums)+1
    assert all(sha(z.read(n))==h for n,h in sums.items())
assert dest.stat().st_size<512*1024*1024
print('VERIFIED TRANCE PAD ZIP',dest, dest.stat().st_size, file_sha(dest))
