"""Match the shipped 0.9.28 Trance Controls test, not the QA native-edge build.
Exact tracked header blob ac101927ada1734291a01a803edf70dbc2a178e3 is
shared by the shipped DSP source 9361cbf... and delivery 8654f185...
The original verified Windows cache workflow 51999271597 patched only
diagnosticRenderRate, using QA native-edge/legacy defaults OFF.
Both accepted line-ending pairs are checked; Windows CRLF result is the
exact digest required by verify_figbug_cached_build_0928.py.
"""
from pathlib import Path
import hashlib,json
p=Path('native-vst3/Source/PluginProcessor.h')
b=p.read_bytes()
old=b'int diagnosticRenderRate=processingOversampling;'
new=b'int diagnosticRenderRate=1;'
expected={
 '46d025c327a9e3f18edc0f771001fb169aedf2a85d9535e1b757e22ae19b7808':'4da025c822fdb2dbe11e8a49492d9031474e27f32bb2835726c87ec1f392a3ab',
 '006f5f339b4ec60c9661dbc35250928e6fc560aff8cfe1cad5051075c71f2265':'f4fdc72f3d77a4869e4a0ab3c1e9af8943ed328d8acb4022b667f74aea0ab494',
}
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
print('Exact shipped Windows native rate selection reproduced:',proof)
