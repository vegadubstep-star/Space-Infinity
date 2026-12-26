"""Reuse only the byte-identical previously qualified audio binary; rebuild independent host."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,sys
B=Path('native-vst3/build');A=Path('release/audit');PRIOR=Path('release/qualified/release/audit')
BASE='9361cbfcb6724017d7a9ffb4572fa943bdb6daf1';RUN='51999271597';CACHE='figbug-0928-ensemble-mono-fix-9361cbfcb6724017d7a9ffb4572fa943bdb6daf1'
PINNED={
  "CACHED_BUILD_REUSE.json": "b5a59ec397897eb51867b41804f471ec86e774202dfdd248d6bd26af310a2080",
  "FACTORY_AUDIO_AUDIT.txt": "3792e4a2fd8fb97927a664069634c305c6edaf3994f9ea17f1c2f0741e8c8ca1",
  "EXPERIMENTAL_FACTORY_PIN.json": "eb619ba1186b20d5138f6f30faaa0a6363314a32c467a46e6f169612ed9b22b7",
  "collection-premium-dry_1.json": "4d7e4c610e5690e92c43d9bbe241cd0520be0c70598bf9d6a6677628883fde17",
  "FIGBUG_128_REPEAT_MISS.txt": "74fd8d2d6327037a5722b242cd014211025c01046a1967ef89aa541c711e890f",
  "FIGBUG_16NOTE_512_REPEAT_FAIL.txt": "205ff688e294aec64d85fe910ee849abb4e939ee58798da8ae624e3d346f318b",
  "FIGBUG_16NOTE_512_SELECTION.json": "e8f2dacf790b7897e89b61a2be427e56a5040a396ef82413bcf6e38904c2bf38",
  "FIGBUG_INTEGRATED.txt": "508244e14632179d6c476e46137d5e576b500a9ae36645811925d1934cc4e17f",
  "FIGBUG_INTEGRATED_REPEAT.txt": "58895e5a515ec3b4bba55eacae2a417972ab0b905fd2ab87597a2e85dccda8a7",
  "FIGBUG_PREVIOUS_SELECTION.json": "63ca99446278f3fc7f34a6ba0ff30a2455e21d71219b5cb220a100792f02205c",
  "FIGBUG_RATE_PROBE.txt": "d6f9cbbafb88e389ce9dfcf09c855edba190886a2a09797d9a2e871491ef11a6",
  "FIGBUG_RATE_SELECTION.json": "aae91e9c56ff46c4de27c62e13f1a4db153a4e0baabc4173271a040d671a5c23",
  "NATIVE_TESTS.txt": "7dc5d10b6bc6b21074a9c4fa5f5105a9af75b155510a7ebe7a0437bd54eb3323",
  "INSTALLER_TESTS.txt": "c311e495788125ce97ab56a82828520fafbf8f18a6b0429c67b534f97de41200",
  "ROLLBACK_TESTS.txt": "9bccfb5826f73707fd812bf284a4e523607aaebc28d2b8abb0b3f19c6450301c"
}
def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def unique(name,binary=False):
    x=[p for p in B.rglob(name) if p.is_file() and (not binary or 'x86_64-win' in p.parts)]
    assert len(x)==1,(name,x)
    return x[0]
def record():
    return {'vst3_sha256':sha(unique('SPACE INFINITY.vst3',True)),
            'smoke_sha256':sha(unique('SpaceInfinitySmoke.exe')),
            'state_host_sha256':sha(unique('SpaceInfinityExperimentalStateHost.exe'))}
def jsonread(p):return json.loads(p.read_text(encoding='utf-8-sig'))
action=sys.argv[1]
if action=='prepare':
    subprocess.run(['git','diff','--quiet',BASE,'HEAD','--','native-vst3'],check=True)
    for name,digest in PINNED.items():assert sha(PRIOR/name)==digest,name
    selection=jsonread(PRIOR/'FIGBUG_RATE_SELECTION.json')
    assert selection['commit']==BASE and selection['qualification_pending'] and (selection['selected_rate'],selection['selected_block'],selection['selected_target'])==(1,512,8)
    old=jsonread(PRIOR/'CACHED_BUILD_REUSE.json')
    assert old['production_binary_rebuilt'] and old['test_harness_rebuilt']
    proof=record()
    assert all(proof[k]==old['after'][k] for k in ('vst3_sha256','smoke_sha256')),'Qualified binary cache mismatch'
    assert sha(Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip'))==jsonread(PRIOR/'EXPERIMENTAL_FACTORY_PIN.json')['pinned_archive_sha256']
    for name in PINNED:
        if name in ('INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt'):
            shutil.copyfile(PRIOR/name,A/('PRIOR_'+name))
        elif name=='FIGBUG_RATE_SELECTION.json':
            shutil.copyfile(PRIOR/name,A/'QUALIFIED_SOURCE_SELECTION.json')
            shutil.copyfile(PRIOR/name,A/name)
        else:shutil.copyfile(PRIOR/name,A/name)
    header=Path('native-vst3/Source/PluginProcessor.h')
    original=header.read_bytes()
    assert hashlib.sha256(original).hexdigest()==selection['source_header_before']
    patched=original.replace(b'int diagnosticRenderRate=processingOversampling;',b'int diagnosticRenderRate=1;')
    assert hashlib.sha256(patched).hexdigest()==selection['source_header_after']
    header.write_bytes(patched)
    baseline=int(subprocess.check_output(['git','show','-s','--format=%ct',BASE],text=True).strip())
    for name in subprocess.check_output(['git','ls-files','-z','native-vst3']).decode().split('\0'):
        if name and Path(name).is_file() and not name.startswith('native-vst3/build/'):os.utime(name,(baseline,baseline))
    host=Path('native-vst3/Tests/ExperimentalStateHost0928.cpp')
    assert sha(host)==sha(Path('scripts/ExperimentalStateHost0928.cpp'))
    data={'qualified_source_commit':BASE,'qualified_workflow_run':RUN,'cache_key':CACHE,'before':proof,'pinned_report_sha256':PINNED,'delivery_commit':os.environ['GITHUB_SHA'],'delivery_run':os.environ['GITHUB_RUN_ID']}
    (A/'DELIVERY_CACHE_REUSE.json').write_text(json.dumps(data,indent=2)+'\n')
    with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8') as out:out.write('FIGBUG_RATE=1\nFIGBUG_BLOCK=512\nFIGBUG_TARGET_NOTES=8\n')
    print('EXACT QUALIFIED DSP AND SMOKE RESTORED',proof,flush=True)
elif action=='verify':
    data=jsonread(A/'DELIVERY_CACHE_REUSE.json');data['after']=record()
    assert all(data['before'][k]==data['after'][k] for k in ('vst3_sha256','smoke_sha256')),'Previously qualified VST3/smoke changed'
    assert data['before']['state_host_sha256']!=data['after']['state_host_sha256'],'Independent host did not rebuild'
    data['qualified_production_binary_unchanged']=True;data['independent_host_rebuilt']=True
    (A/'DELIVERY_CACHE_REUSE.json').write_text(json.dumps(data,indent=2)+'\n')
    print('EXACT QUALIFIED DSP UNCHANGED, INDEPENDENT HOST REBUILT',data['after'],flush=True)
else:raise RuntimeError(action)
