"""A changed file must rebuild even if its commit predates cached compilation."""
from pathlib import Path
import importlib.util,os,tempfile,time
spec=importlib.util.spec_from_file_location('cache',Path(__file__).resolve().parents[1]/'restore-native-cache-times.py');cache=importlib.util.module_from_spec(spec);spec.loader.exec_module(cache)
with tempfile.TemporaryDirectory() as tmp:
 root=Path(tmp);build=root/'native-vst3/build';build.mkdir(parents=True);names=['native-vst3/Source/Changed.cpp','native-vst3/Source/Stable.h']
 for name in names:
  p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('old source');os.utime(p,ns=(time.time_ns()-200_000_000_000,)*2)
 stable=(root/names[1]).stat().st_mtime_ns
 cache.record(root,build,names)
 output=build/'cached.obj';output.write_bytes(b'object');future=time.time_ns()+100_000_000_000;os.utime(output,ns=(future,future))
 (root/names[0]).write_text('new source');os.utime(root/names[0],ns=(future-50_000_000_000,)*2)
 report=cache.restore(root,build,names)
 assert report['content_verified_inputs']==1 and report['forced_fresh_inputs']==1
 assert (root/names[0]).stat().st_mtime_ns>output.stat().st_mtime_ns
 assert (root/names[1]).stat().st_mtime_ns==stable
 (build/cache.MANIFEST).unlink();report=cache.restore(root,build,names)
 assert report['unverified_cache'] and report['forced_fresh_inputs']==2
 assert all((root/name).stat().st_mtime_ns>output.stat().st_mtime_ns for name in names)
print('Native cache: unchanged-content reuse, changed-content rebuild despite newer cached objects, and unverified-cache invalidation passed')
