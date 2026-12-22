"""Native component parity/performance; isolated numbers, not callback data."""
import pathlib,subprocess,platform
root=pathlib.Path("native-vst3/build")
directory=pathlib.Path("release/realtime/components")
directory.mkdir(parents=True,exist_ok=True)
tests=["SharedVoiceControls","CircuitVoicingPair","WarpedBuiltinStack","SignatureNeon","DynamicBuiltinStack","DriftFast","SharedCutoffTarget","LfoFrameMemo","PackedMip0","SampleSIMD","PositiveSaw8","PackedBuiltinMips","StackGeometryCache"]
if platform.machine().lower() in ("amd64","x86_64"):
    tests += ["PostVoiceSoA","PositiveSaw","PositivePulse","AdjacentTable","VectorWarp"]
if platform.machine().lower() in ("arm64","aarch64"):
    tests += ["UnisonTableNeonProbe","UnisonNeonContiguous","PositiveNeon"]
for name in tests:
    stem="SpaceInfinity"+name+"Core"
    candidates=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in (stem,stem+".exe")]
    assert len(candidates)==1, (stem,candidates)
    p=subprocess.run([str(candidates[0]),"poly" if name=="SharedVoiceControls" else "bench"],capture_output=True,text=True,timeout=300)
    (directory/(name+".txt")).write_text(p.stdout+"\n"+p.stderr)
    print(stem,p.stdout,p.stderr,sep="\n",flush=True)
    p.check_returncode()

