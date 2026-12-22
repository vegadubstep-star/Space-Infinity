import pathlib, subprocess, sys
root=pathlib.Path('native-vst3/build/SpaceInfinitySmoke_artefacts')
names={'Space Infinity Smoke','SpaceInfinitySmoke','Space Infinity Smoke.exe','SpaceInfinitySmoke.exe'}
candidates=[p.resolve() for p in root.rglob('*') if p.is_file() and p.name in names]
assert len(candidates)==1, candidates
kind=sys.argv[1]
arg='--warm-ensemble-0928' if kind=='warm' else '--realtime-stress-0928'
subprocess.run([str(candidates[0]),arg,str(pathlib.Path('release/realtime',kind).resolve())],check=True)
