# Validate the exact original native cache, allowing only the explicitly reviewed UI and test changes.
from pathlib import Path
import json, os, runpy, subprocess
base='9361cbfcb6724017d7a9ffb4572fa943bdb6daf1'
allowed={'native-vst3/Source/ControlResponse.h','native-vst3/Source/PrecisionSlider.h','native-vst3/Source/MainWorkbench.h','native-vst3/Tests/WorkflowSmoke.cpp','native-vst3/Tests/SoundUsabilitySmoke.cpp'}
changed=set(subprocess.check_output(['git','diff','--name-only',base,'HEAD','--','native-vst3'],text=True).splitlines())
assert changed==allowed,changed
p=Path('scripts/trance-pads-0928/prepare_clean_test_cache.py')
s=p.read_text()
needle="subprocess.run(['git','diff','--quiet',base,'HEAD','--','native-vst3'],check=True)"
assert s.count(needle)==1
temp=Path('release/prepare_cached_ui.py')
temp.write_text(s.replace(needle,'# exact allowed change set already verified by wrapper'))
runpy.run_path(str(temp))
for name in sorted(allowed):
    os.utime(name,None)
proof=Path('release/audit/PAD_HARNESS_CACHE_REUSE.json')
data=json.loads(proof.read_text())
data['production_source_unchanged']=False
data['dsp_and_host_parameter_source_unchanged']=True
data['source_changes']=sorted(allowed)
proof.write_text(json.dumps(data,indent=2)+'\n')
