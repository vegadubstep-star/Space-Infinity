# Exact candidate header hashes, with the previously shipped native rate patch only.
from pathlib import Path
import hashlib,json
p=Path('native-vst3/Source/PluginProcessor.h')
b=p.read_bytes()
old=b'int diagnosticRenderRate=processingOversampling;'
new=b'int diagnosticRenderRate=1;'
expected={'3db01425edec4e1f818ac2a26bb77ec10e44422c352ec794e91bf32ad0b3b926': '4fcaf89d98834d2b3aafe4ce107547b33a4516f9fb1966af915e072bc468cb65', '439d9f57ed28a094ce7c4ab18c3aee98131c3f98d1fcde88e553f5fdc9ca844f': 'f7c31197c210686f534c04e3a84f9ff3ebd9803e4fd34a2c7f6987567cb28928'}
sha=lambda x:hashlib.sha256(x).hexdigest()
assert b.count(old)==1 and sha(b) in expected
assert b'bool diagnosticNativeEdges=false;' in b and b'bool diagnosticCompactMip=false;' in b
patched=b.replace(old,new,1)
assert sha(patched)==expected[sha(b)]
p.write_bytes(patched)
proof={'original_header_sha256':sha(b),'installed_header_sha256':sha(patched),
 'native_rate':1,'qa_native_edge_default':False,'qa_legacy_lod_default':False,'qa_legacy_dependency_default':False,
 'original_build_run':51999271597,'original_control_build_run':52081542132,'delivered_run':52086039155}
Path('release/filter-audit/private-rate-proof.json').write_text(json.dumps(proof,indent=2)+'\n')
print('Exact native rate selection reproduced for master headroom candidate:',proof)
