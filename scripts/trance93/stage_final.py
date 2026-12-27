"""Verify exact native audio and control proof, prepare final bank and targeted migration test.
Do not rebuild production binary during packaging; only compile the migration test.
"""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,zipfile
R=Path('release');A=R/'audit';P=R/'trance93';B=Path('native-vst3/build')
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def one(root,name):
    result=list(root.rglob(name));assert len(result)==1,(root,name,result);return result[0]
base='9361cbfcb6724017d7a9ffb4572fa943bdb6daf1'
allowed={'native-vst3/Source/ControlResponse.h','native-vst3/Source/PrecisionSlider.h','native-vst3/Source/MainWorkbench.h','native-vst3/Tests/WorkflowSmoke.cpp','native-vst3/Tests/SoundUsabilitySmoke.cpp'}
# Three legacy control test headers asserted the old travel law and 1s clamp.
# Only these additional test headers are allowed, and only the smoke target is rebuilt.
updated_tests={'native-vst3/Tests/ExpressionChecks.h','native-vst3/Tests/ControlResponseChecks.h','native-vst3/Tests/HundredRefinementChecks.h'}
assert set(subprocess.check_output(['git','diff','--name-only',base,'HEAD','--','native-vst3'],text=True).splitlines())==allowed|updated_tests
control=read(one(R/'qualified-controls','CONTROL_BUILD_PROOF.json'))
assert control['control_scaling_native_pass'] and control['dsp_and_host_parameter_source_unchanged']
assert set(control['source_changes'])==allowed
binary=B/'SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3/Contents/x86_64-win/SPACE INFINITY.vst3'
assert sha(binary)==control['new_vst3_sha256']
cal=R/'calibrated-native'/'trance93';warm=R/'warm-core'/'pad-audit'
proof=read(cal/'MIGRATION.json')
assert proof['original_archive_sha256']=='3993814afbf53dbd9507984fe54de30d7e850dc4b360070013037f9342e923b1'
assert sha(warm/'Space-Infinity-Factory-Batch.zip')==proof['original_archive_sha256']
bank=cal/'Space-Infinity-Factory-Batch.zip';assert sha(bank)==proof['refreshed_archive_sha256']
assert proof['factory_count']==119 and proof['changed_nonpads']==93 and proof['untouched_pads']==26
audio=read(cal/'full/collection-premium-dry_1.json');old=read(warm/'collection-premium-dry_1.json')
preview=read(one(R/'calibrated-preview','collection-trance93-preview_1.json'))
assert len(audio)==93 and len(preview)==16 and len(old)==119
assert all(x['passed'] and not x['failures'] for x in audio+preview+old)
with zipfile.ZipFile(bank) as z,zipfile.ZipFile(warm/'Space-Infinity-Factory-Batch.zip') as w:
    assert z.testzip() is None
    manifest={x['name']:x for x in json.loads(z.read('Bank.json'))['presets']}
    previous={x['name']:x for x in json.loads(w.read('Bank.json'))['presets']}
    assert len(manifest)==len(previous)==119 and manifest.keys()==previous.keys()
    for name,row in manifest.items():
        assert hashlib.sha256(z.read(row['file'])).hexdigest()==row['sha256']
        if row['category']=='Pads':
            assert row==previous[name] and z.read(row['file'])==w.read(row['file'])
    pads=[x for x in old if x['metrics']['category']=='Pads']
    assert len(pads)==26
    for x in audio+preview+pads:assert x['metrics']['native_input_sha256']==manifest[x['name']]['sha256'],x['name']
    assert len({x['name'] for x in audio+pads})==119
# Safety and peak headroom are from actual native reports, not model estimates.
levels=[]
for row in audio:
    m=row['metrics'];k=[k for k in ('low','mid','high','chord','wet_mid') if k in m]
    peak=max(m[key]['true_peak_4x'] for key in k)
    assert all(m[key]['finite'] for key in k) and peak<.99,(row['name'],peak)
    levels.append(dict(name=row['name'],category=m['category'],dry_mid_lufs=m['mid']['lufs'],wet_mid_rms=m['wet_mid']['rms'],peak=peak))
for row in preview:
    m=row['metrics']
    assert all(m[k]['finite'] and m[k]['true_peak_4x']<.99 for k in ('dry_closed','dry_open','wet_closed','wet_open')),row['name']
P.mkdir(parents=True,exist_ok=True)
shutil.copyfile(bank,P/'Space-Infinity-Factory-Batch.zip')
shutil.copyfile(cal/'MIGRATION.json',P/'MIGRATION.json')
shutil.copyfile(cal/'full/collection-premium-dry_1.json',P/'NEW_93_AUDIO.json')
(P/'ALL_119_AUDIO.json').write_text(json.dumps(audio+pads,indent=2)+'\n')
(P/'QUALIFIED_LEVELS.json').write_text(json.dumps(levels,indent=2)+'\n')
shutil.copyfile(one(R/'calibrated-preview','collection-trance93-preview_1.json'),P/'MACRO_PREVIEW.json')
# Cached production header was already compiled with the selected native rate.
selection=read(one(R/'qualified','FIGBUG_RATE_SELECTION.json'));header=Path('native-vst3/Source/PluginProcessor.h')
raw=header.read_bytes();assert hashlib.sha256(raw).hexdigest()==selection['source_header_before']
patched=raw.replace(b'int diagnosticRenderRate=processingOversampling;',b'int diagnosticRenderRate=1;')
assert hashlib.sha256(patched).hexdigest()==selection['source_header_after'];header.write_bytes(patched)
baseline=int(subprocess.check_output(['git','show','-s','--format=%ct',base],text=True).strip())
for name in subprocess.check_output(['git','ls-files','-z','native-vst3']).decode().split('\0'):
    if name and Path(name).is_file() and not name.startswith('native-vst3/build/'):os.utime(name,(baseline,baseline))
for name in ('ExperimentalStateHost0928.cpp','PadBankAudit0928.h'):
    p=Path('native-vst3/Tests')/name
    if p.exists():os.utime(p,(baseline,baseline))
for name in sorted(updated_tests):os.utime(name,None)
# Adapt only prior test harness target, preserving its exact original 52 stress tests.
s=Path('scripts/trance-pads-0928/PadBankAudit0928.h').read_text()
assert s.count('n!=26')==1 and s.count('back!=26')==1
s=s.replace('n!=26','n!=93').replace('replace exactly 26 states','replace exactly 93 states').replace('back!=26','back!=93').replace('old pad backup count','old nonpad backup count').replace('PAD_MIGRATION_PASS old=119 replaced=26 backups=','TRANCE93_MIGRATION_PASS old=119 replaced=93 backups=').replace('<<" unchanged=93"','<<" unchanged=26"')
# Original state and corresponding changed bank are tested through actual PresetLibrary.
Path('native-vst3/Tests/PadBankAudit0928.h').write_text(s)
# Explicitly wire the test-only command line dispatcher. The ordinary smoke
# executable returns zero for an unrecognised argument, so require the specific
# migration and stress markers in the workflow as well.
smoke=Path('native-vst3/Tests/Smoke.cpp')
source=smoke.read_text()
include='#include "FigBugIntegratedSmoke.h"'
entry='    juce::ScopedJuceInitialiser_GUI gui;'
assert source.count(include)==1 and source.count(entry)==1 and '--pad-bank-0928' not in source
source=source.replace(include,include+'\n#include "PadBankAudit0928.h"').replace(entry,entry+'\n    if(argc>1&&juce::String(argv[1])=="--pad-bank-0928")return padbank0928::run();')
smoke.write_text(source)

# Stage only exact audited bytes. Native resource copy in production is explicit.
shutil.copyfile(bank,Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip'))
shutil.copyfile(bank,binary.parent.parent/'Resources/Space-Infinity-Factory-Batch.zip')
assert sha(binary)==control['new_vst3_sha256']
# Actual rollback uses verified 0.9.27 original bank; directly compare the
# true 119-row provenance rather than pretending only 26 pads changed.
rb=Path('scripts/verify_experimental_rollback_0928.ps1')
source=rb.read_text()
needle=next(line for line in source.splitlines() if 'Factory bank differs from rollback version.' in line)
replacement=r"""$migration=Get-Content -LiteralPath (Join-Path $release 'trance93/MIGRATION.json') -Raw | ConvertFrom-Json
$oldBank=(Get-FileHash (Join-Path $time "old\SPACE INFINITY.vst3\$bankRel")).Hash.ToLower()
$newBank=(Get-FileHash (Join-Path $time "new\SPACE INFINITY.vst3\$bankRel")).Hash.ToLower()
if ($oldBank -ne '79d599c6abc0299d5202b409f4b80d8f14cbca1dba5848c2020dea8a745c5067' -or $newBank -ne $migration.refreshed_archive_sha256 -or $oldBank -eq $newBank -or $migration.changed_nonpads -ne 93 -or $migration.untouched_pads -ne 26) { throw 'Actual original and final bank hashes do not match qualification.' }"""
source=source.replace(needle,replacement)
needle=next(line for line in source.splitlines() if 'Wrong installed binary $version' in line)
source=source.replace(needle,needle+"""
    $expectedBank=if ($version -eq '0.9.27') {$oldBank} else {$newBank}
    if ((Get-FileHash -LiteralPath (Join-Path $installed $bankRel)).Hash.ToLower() -ne $expectedBank) { throw "Wrong installed factory bank $version" }
    Write-Output "INSTALLED FACTORY BANK VERIFIED $version $expectedBank"
""")
rb.write_text(source)
print('Exact final bank: 93 fresh native rows, 26 byte-identical prior pad rows; 16 macro endpoints and UI binary pinned.')
