"""Native component parity/performance; isolated numbers, not callback data."""
import pathlib,subprocess,platform
root=pathlib.Path("native-vst3/build")
directory=pathlib.Path("release/realtime/components")
directory.mkdir(parents=True,exist_ok=True)
tests=["EnvelopeFinished","StereoSvf","StereoColour"]
if platform.machine().lower() in ("x86_64","amd64"):
    tests += [f"{w}Contiguous" for w in ("Saw","Pulse","Sine","Table")]
for name in tests:
    stem="SpaceInfinity"+name+"Core"
    candidates=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in (stem,stem+".exe")]
    assert len(candidates)==1, (stem,candidates)
    p=subprocess.run([str(candidates[0]),"bench"],capture_output=True,text=True,timeout=180)
    (directory/(name+".txt")).write_text(p.stdout+"\n"+p.stderr)
    print(stem,p.stdout,p.stderr,sep="\n",flush=True)
    p.check_returncode()
