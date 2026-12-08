"""Reuse compiler inputs only when their content matches a completed build.

Commit times cannot identify changed cache inputs: a cached object can finish
compiling after a newer commit was created. Store content hashes after a full
successful build, and force changed or unverified inputs newer than outputs.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = '.infinity-compiler-inputs.json'

def paths(root, names=None):
    if names is None:
        names = subprocess.check_output(['git', 'ls-files', '--', 'native-vst3', 'scripts'], cwd=root, text=True, encoding='utf-8').splitlines()
    return [(name, root/name) for name in names if (root/name).is_file() and not (root/name).is_symlink()]

def record(root, build, names=None):
    entries = {name:dict(sha256=hashlib.sha256(path.read_bytes()).hexdigest(),mtime_ns=path.stat().st_mtime_ns) for name,path in paths(root,names)}
    build.mkdir(parents=True,exist_ok=True)
    (build/MANIFEST).write_text(json.dumps(dict(version=1,files=entries),sort_keys=True)+'\n')
    return len(entries)

def restore(root, build, names=None):
    manifest=build/MANIFEST
    cached=json.loads(manifest.read_text()).get('files',{}) if manifest.is_file() else {}
    outputs=[f.stat().st_mtime_ns for f in build.rglob('*') if f.is_file() and f.suffix.lower() in ('.obj','.o','.lib','.a','.exe','.dll')]
    fresh=max(time.time_ns(),max(outputs,default=0)+1_000_000_000)
    reused=changed=0
    for name,path in paths(root,names):
        prior=cached.get(name)
        same=prior and prior.get('sha256')==hashlib.sha256(path.read_bytes()).hexdigest()
        stamp=int(prior['mtime_ns']) if same else fresh
        os.utime(path,ns=(stamp,stamp))
        if same: reused+=1
        else: changed+=1
    return dict(content_verified_inputs=reused,forced_fresh_inputs=changed,unverified_cache=not bool(cached))

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--record',action='store_true');options=parser.parse_args()
    build=ROOT/'native-vst3/build'
    if options.record: print('Recorded completed compiler input hashes:',record(ROOT,build))
    else: print('Native cache:',json.dumps(restore(ROOT,build)))
