"""Inject isolated clean-warp research into the CI checkout only."""
import pathlib, shutil, subprocess
root=pathlib.Path(__file__).resolve().parents[1]
src=root/"scripts/research-clean-warp-0928"
subprocess.run(["git","apply","--check",str(src/"inject.patch")],cwd=root,check=True)
subprocess.run(["git","apply",str(src/"inject.patch")],cwd=root,check=True)
for name in ("WarpProbe.h","WarpProbe.cpp","CleanWarpSaw.h","WarpVector.h","WarpOpt.h"):
    dst=root/"native-vst3/Source"/name
    assert not dst.exists(),dst
    shutil.copyfile(src/name,dst)
