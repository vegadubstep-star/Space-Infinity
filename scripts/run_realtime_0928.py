import pathlib, subprocess, sys
root=pathlib.Path('native-vst3/build/SpaceInfinitySmoke_artefacts')
names={'Space Infinity Smoke','SpaceInfinitySmoke','Space Infinity Smoke.exe','SpaceInfinitySmoke.exe'}
candidates=[p.resolve() for p in root.rglob('*') if p.is_file() and p.name in names]
assert len(candidates)==1, candidates
subprocess.run([str(candidates[0]),'--realtime-stress-0928',str(pathlib.Path('release/realtime',sys.argv[1]).resolve())],check=True)
