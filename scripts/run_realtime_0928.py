import pathlib, subprocess, sys, json, time, platform, os
import psutil
root=pathlib.Path('native-vst3/build/SpaceInfinitySmoke_artefacts')
names={'Space Infinity Smoke','SpaceInfinitySmoke','Space Infinity Smoke.exe','SpaceInfinitySmoke.exe'}
candidates=[p.resolve() for p in root.rglob('*') if p.is_file() and p.name in names]
assert len(candidates)==1, candidates
kind=sys.argv[1]
directory=pathlib.Path('release/realtime',kind).resolve()
directory.mkdir(parents=True,exist_ok=True)
arg={'warm':'--warm-ensemble-0928','sparse':'--sparse-unison-0928','kernel':'--candidate13-unison-0928','packet':'--candidate14-table-0928','note-packet':'--candidate15-packet-0928','note-pipeline':'--candidate16-pipeline-0928','specialization':'--candidate17-specialization-0928','sample-pitch':'--candidate17-sample-pitch-0928'}.get(kind,'--realtime-stress-0928')
command=[str(candidates[0]),arg,str(directory)]
start=time.monotonic()
with subprocess.Popen(command) as child:
    process=psutil.Process(child.pid)
    rss=[]
    while child.poll() is None:
        try: rss.append(process.memory_info().rss)
        except (psutil.NoSuchProcess,psutil.AccessDenied): pass
        time.sleep(.25)
    code=child.wait()
machine=dict(platform=platform.platform(),machine=platform.machine(),processor=platform.processor(),
             logical_cpu_count=psutil.cpu_count(),physical_cpu_count=psutil.cpu_count(logical=False),
             runner_os=os.environ.get('RUNNER_OS'),runner_arch=os.environ.get('RUNNER_ARCH'),
             runner_label=os.environ.get('RUNNER_NAME'),total_ram_bytes=psutil.virtual_memory().total)
report=dict(machine=machine,return_code=code,elapsed_seconds=time.monotonic()-start,
            peak_sampled_rss_bytes=max(rss,default=None),rss_sample_count=len(rss),
            note='RSS of Smoke main process sampled every 0.25 seconds (includes preset/wav data and GUI process); not a true high-water mark.')
(directory/'process-memory.json').write_text(json.dumps(report,indent=2))
if code: raise subprocess.CalledProcessError(code,command)

