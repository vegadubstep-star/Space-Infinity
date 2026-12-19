"""Diagnostic-only Apple Silicon run. Does not change release test requirements."""
import json, os, pathlib, re, subprocess, sys, shutil, time
root=pathlib.Path.cwd()
build=root/'native-vst3/build'
out=root/'release/audit'
out.mkdir(parents=True,exist_ok=True)
env=os.environ.copy()
data=json.loads(subprocess.check_output(['ctest','--test-dir',str(build),'-C','Release','--show-only=json-v1'],text=True))
tests={x['name']:x for x in data['tests']}
selected=['SpaceInfinitySignatureHost','SpaceInfinityPremiumDryHost','SpaceInfinitySpaceStack','SpaceInfinityStudioWorkflow','SpaceInfinitySamplerHybrid','SpaceInfinityCreativeWorkflow','SpaceInfinityUsability','SpaceInfinityPresetFxRack','SpaceInfinitySoundCharacter','SpaceInfinityStudioSmoke','SpaceInfinitySamplePan']
assert all(n in tests for n in selected)
# Test under CTest exactly as in the production workflow, sequentially for clean logs.
pattern='^('+'|'.join(selected)+')$'
with (out/'ctest-diagnostic.txt').open('w') as f:
    p=subprocess.run(['ctest','--test-dir',str(build),'-C','Release','--output-on-failure','--parallel','1','-R',pattern,'--output-junit',str(out/'ctest-diagnostic.xml')],stdout=f,stderr=subprocess.STDOUT,text=True)
print((out/'ctest-diagnostic.txt').read_text(errors='replace'),flush=True)
# Debug the major crash families individually; isolate processes with the original commands.
for name in ['SpaceInfinityUsability','SpaceInfinityPresetFxRack','SpaceInfinitySoundCharacter','SpaceInfinityStudioSmoke','SpaceInfinitySamplePan']:
    cmd=tests[name]['command']
    args=['xcrun','lldb','--batch','-o','settings set target.disable-aslr false','-o','run','-k','thread backtrace all','-k','image list -o -f','--',*cmd]
    dst=out/(name+'-lldb.txt')
    print('DEBUG',name,flush=True)
    try:
        with dst.open('w') as f:
            subprocess.run(args,cwd=build,env=env,stdout=f,stderr=subprocess.STDOUT,text=True,timeout=180,check=False)
    except subprocess.TimeoutExpired:
        with dst.open('a') as f:f.write('Debugger timeout\n')
    lines=dst.read_text(errors='replace')
    print(lines[:35000],flush=True)
# macOS may deliver the crash reports asynchronously.
time.sleep(4)
crashes=pathlib.Path.home()/'Library/Logs/DiagnosticReports'
if crashes.is_dir():
    for f in crashes.iterdir():
        if f.is_file() and ('infinity' in f.name.lower() or 'smoke' in f.name.lower()) and f.suffix in ('.ips','.crash'):
            shutil.copyfile(f,out/f.name)
            print('Preserved native crash report:',f.name)
if p.returncode:
    print('Original CTest gate failed (diagnostic only).',flush=True)
sys.exit(p.returncode)
