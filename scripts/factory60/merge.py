"""Reuse unchanged payloads only; keep each native renderer's real provenance."""
from pathlib import Path
import argparse, hashlib, json, shutil, subprocess
from identity import engine_identity, ROOT
p=argparse.ArgumentParser();p.add_argument('baseline',type=Path);p.add_argument('changed',type=Path);p.add_argument('output',type=Path);p.add_argument('--baseline-source',required=True);a=p.parse_args()
read=lambda f:json.loads(f.read_text())
old,new=read(a.baseline/'INPUTS.json'),read(a.changed/'INPUTS.json')
old_engine=engine_identity(a.baseline_source);assert old_engine==engine_identity()
assert not subprocess.check_output(['git','diff',a.baseline_source,'--','native-vst3/Source','native-vst3/CMakeLists.txt','native-vst3/Samples','native-vst3/Assets'],cwd=ROOT), 'Native code, compiler configuration or recording dependencies changed'
assert new['engine_source_sha256']==old_engine['engine_source_sha256']
assert old['resources_sha256']==new['resources_sha256']
catalog=read(ROOT/'native-vst3/Presets/Factory60/Catalogue.json');assert catalog['bank_sha256']==new['bank_sha256']
assert hashlib.sha256((ROOT/'native-vst3/Presets/Factory60/Infinity_Factory_60.zip').read_bytes()).hexdigest()==catalog['bank_sha256']
expected={int(r['id'][1:]):r for r in catalog['presets']}
a.output.mkdir(parents=True,exist_ok=True);origins=[]
for group in ('max','controls-max','curation'):
    rows={r['id']:(r,old) for r in read(a.baseline/(group+'.json'))}
    changed=read(a.changed/(group+'.json'))
    for r in changed:rows[r['id']]=(r,new)
    assert set(rows)==set(expected)
    result=[]
    for i,(row,source) in sorted(rows.items()):
        assert row['metrics']['native_input_sha256']==expected[i]['sha256'], (group,i,'changed payload lacks fresh evidence')
        assert row['name']==expected[i]['name'] and row['passed'] and not row['failures']
        row['evidence_origin']=dict(renderer_sha256=source['renderer_sha256'],bank_container_sha256=source['bank_sha256'],resources_sha256=source['resources_sha256'],engine_source_sha256=old_engine['engine_source_sha256'])
        result.append(row)
    (a.output/(group+'.json')).write_text(json.dumps(result,indent=2)+'\n')
    origins.append(dict(group=group,fresh_payloads=[r['id'] for r in changed],unchanged_payloads_reused=60-len(changed)))
provenance=dict(**new,verification_mode='Per-preset exact native input hashes; changed payloads rerendered, unchanged payload results reused with identical native implementation and recording resources.',render_batches=origins,baseline_renderer=old,baseline_source_attestation=dict(commit=a.baseline_source,**old_engine))
(a.output/'INPUTS.json').write_text(json.dumps(provenance,indent=2)+'\n')
print('Verified 60 shipping payloads in each of three groups, retaining actual renderer identities.')
