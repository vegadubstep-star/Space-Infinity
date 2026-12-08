"""Fingerprint native implementation separately from replaceable bank bytes."""
from pathlib import Path
import hashlib, io, json, subprocess, tarfile
ROOT=Path(__file__).resolve().parents[2]
def engine_identity(revision=None):
    paths=['native-vst3/Source','native-vst3/CMakeLists.txt']
    if revision:
        data=subprocess.check_output(['git','archive',revision,*paths],cwd=ROOT)
        with tarfile.open(fileobj=io.BytesIO(data)) as archive:
            files={m.name:hashlib.sha256(archive.extractfile(m).read()).hexdigest() for m in archive.getmembers() if m.isfile()}
    else:
        names=subprocess.check_output(['git','ls-files',*paths],cwd=ROOT,text=True).splitlines()
        files={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    digest=hashlib.sha256(json.dumps(files,sort_keys=True,separators=(',',':')).encode()).hexdigest()
    return dict(engine_source_sha256=digest,engine_source_files=len(files))
