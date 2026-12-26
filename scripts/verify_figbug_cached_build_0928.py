"""Reuse the prior identical production VST3; only the new stress harness is rebuilt."""
from pathlib import Path
import hashlib,json,os,subprocess,sys
B=Path('native-vst3/build');A=Path('release/audit');ROOT=Path('native-vst3')
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def unique(name,binary=False):
    matches=[p for p in B.rglob(name) if p.is_file() and (not binary or 'x86_64-win' in p.parts)]
    assert len(matches)==1,(name,matches)
    return matches[0]
def record():
    vst=unique('SPACE INFINITY.vst3',True);smoke=unique('SpaceInfinitySmoke.exe')
    return {'vst3':str(vst),'vst3_sha256':sha(vst),'smoke':str(smoke),'smoke_sha256':sha(smoke)}
action=sys.argv[1]
out=A/'CACHED_BUILD_REUSE.json'
if action=='prepare':
    assert (B/'CMakeCache.txt').is_file()
    assert sha(ROOT/'Source/PluginProcessor.h')=='f4fdc72f3d77a4869e4a0ab3c1e9af8943ed328d8acb4022b667f74aea0ab494'
    assert subprocess.check_output(['git','rev-parse','HEAD^'],text=True).strip()=='5356fc245626d43b5c4846bf359063464b7077a5'
    subprocess.run(['git','diff','--quiet','HEAD^','HEAD','--','native-vst3/Source','native-vst3/CMakeLists.txt','native-vst3/ThirdParty','native-vst3/Presets'],check=True)
    # Cache restores the exact previous production inputs; preserve incremental
    # timestamps of unchanged inputs only. The changed stress header stays new.
    baseline=int(subprocess.check_output(['git','show','-s','--format=%ct','HEAD^'],text=True).strip())
    tracked=subprocess.check_output(['git','ls-files','-z','native-vst3']).decode().split('\0')
    stress='native-vst3/Tests/FigBugIntegratedSmoke.h'
    for name in tracked:
        if name and name!=stress and Path(name).is_file() and not name.startswith('native-vst3/build/'):
            os.utime(name,(baseline,baseline))
    host=ROOT/'Tests/ExperimentalStateHost0928.cpp'
    assert sha(host)==sha(Path('scripts/ExperimentalStateHost0928.cpp'))
    os.utime(host,(baseline,baseline))
    info={'cache_reused':True,'cache_key':'figbug-0928-native-Windows-6c6e38305e3ddacf3234a26a31e29e1d0331352ae8da900badc576ad58f2cc65',
          'source_parent':'5356fc245626d43b5c4846bf359063464b7077a5','before':record()}
    out.write_text(json.dumps(info,indent=2)+'\n')
    print('Verified existing production VST3 and pre-change smoke hashes; rebuild only the changed test harness.',info,flush=True)
elif action=='verify':
    info=json.loads(out.read_text())
    info['after']=record()
    assert info['before']['vst3_sha256']==info['after']['vst3_sha256'],'Cached production binary changed during harness-only build'
    assert info['before']['smoke_sha256']!=info['after']['smoke_sha256'],'Changed test harness was not rebuilt'
    info['production_binary_unchanged']=True;info['test_harness_rebuilt']=True
    out.write_text(json.dumps(info,indent=2)+'\n')
    print('Actual production VST3 byte-for-byte unchanged; changed stress harness rebuilt.',info,flush=True)
elif action=='fresh':
    out.write_text(json.dumps({'cache_reused':False,'fresh_build':True,'after':record()},indent=2)+'\n')
else: raise RuntimeError(action)
