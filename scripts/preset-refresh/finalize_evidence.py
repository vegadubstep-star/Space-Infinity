"""Publish measured bank evidence only after all 400 final states pass.

This does not manufacture Windows or DAW approval. Those remain separate
checks, and the Windows packaging workflow adds its own actual test result.
"""
import argparse, collections, gzip, hashlib, importlib.util, json, math, zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]

def main():
    p=argparse.ArgumentParser();p.add_argument('work',type=Path);a=p.parse_args();w=a.work
    archive=w/'Factory400_Calibrated.zip'
    with zipfile.ZipFile(archive) as z:
        manifest=json.loads(z.read('Bank.json'));entries={int(x['id'][1:]):x for x in manifest['presets']}
        assert z.testzip() is None
        for x in entries.values():assert hashlib.sha256(z.read(x['file'])).hexdigest()==x['sha256']
    reports=[w/'max-final/part-0/collection-max_1.json',w/'max-final/part-1/collection-max_201.json']
    rows={}
    for f in reports:
        for x in json.loads(f.read_text()):
            i=x['id'];assert i not in rows and x['name']==entries[i]['name']
            assert x['metrics']['key'].endswith(f'_A{i:03d}') and x['metrics']['reference_velocity']==127
            assert x['passed'] and not x['failures'],(i,x['failures'])
            assert x['metrics']['native_input_sha256']==entries[i]['sha256'],'Shipping state changed after native render'
            rows[i]=x
    assert set(rows)==set(entries)==set(range(1,401)),'Incomplete final maximum-velocity run'
    extra=w/'final-open/collection_1.json';sweeps=0
    assert extra.exists(),'Final OPEN sweep checks are missing'
    if extra.exists():
        for x in json.loads(extra.read_text()):
            assert x['passed'] and x['name']==entries[x['id']]['name'] and not x['failures']
            for key in ('open_0','open_50','open_100','sweep'):
                if key in x['metrics']:rows[x['id']]['metrics'][key]=x['metrics'][key]
            if 'sweep' in x['metrics']:sweeps+=1
    assert sweeps>=12,'Incomplete final OPEN sweep checks'
    rows=[rows[i] for i in sorted(rows)]
    scenes=[s for x in rows for s in x['metrics'].values() if isinstance(s,dict) and 'peak' in s]
    peak=max(x['pre_safety_peak'] for x in scenes);tp=max(x['true_peak_4x'] for x in scenes)
    assert peak<1 and tp<1,'Final measurements need more headroom'
    raw=json.loads((w/'V4_LEVEL_REVIEW.json').read_text());assert not raw['native_failures'] and not raw['similarity_candidates']
    spec=importlib.util.spec_from_file_location('bank_review',ROOT/'scripts/anthem-bank/review.py');review=importlib.util.module_from_spec(spec);spec.loader.exec_module(review)
    final_review=review.review(json.loads((ROOT/'native-vst3/Presets/Factory400/Recipes.json').read_text()),{r['id']:r for r in rows},review.RELEASE_TARGETS)
    (w/'FINAL_LEVEL_AND_SIMILARITY_REVIEW.json').write_text(json.dumps(final_review,indent=2)+'\n')
    assert not final_review['native_failures'] and not final_review['similarity_candidates'],final_review['similarity_candidates']
    folder=ROOT/'native-vst3/Presets/Factory400';(folder/'Infinity_Factory_400.zip').write_bytes(archive.read_bytes())
    digest=hashlib.sha256(archive.read_bytes()).hexdigest();catalog=json.loads((folder/'Catalogue.json').read_text())
    catalog.update(minimum_version='0.9.12',bank_sha256=digest,presets=[{k:x[k] for k in ('id','name','category','sha256')} for x in manifest['presets']])
    (folder/'Catalogue.json').write_text(json.dumps(catalog,indent=2)+'\n')
    out=ROOT/'docs/factory-400';payload=json.dumps(rows,indent=2).encode()+b'\n'
    (out/'NATIVE_RENDER_AUDIT.json.gz').write_bytes(gzip.compress(payload,mtime=0))
    (out/'VALIDATION.json').write_text(json.dumps(dict(
        status='passed_native_audio',native_version='0.9.12',presets=400,initial_entries_including_init=401,
        categories=dict(collections.Counter(x['category'] for x in catalog['presets'])),bank_sha256=digest,
        exact_shipping_states_with_native_payload_hashes=400,direct_native_rendered_state_payloads=400,
        shipping_render_scenarios=len(scenes),native_render_failures=0,
        spectral_and_envelope_similarity_candidates=0,similarity_thresholds=dict(spectral_cosine=.995,envelope_cosine=.995),
        similarity_reference='Final shipping repeated/sustained notes at velocity 127; cosine thresholds screen candidates, not individual human listening approval.',
        exact_audio_duplicates=0,reference_performance_lufs=dict(minimum=min(x['metrics']['normal']['lufs'] for x in rows),maximum=max(x['metrics']['normal']['lufs'] for x in rows)),
        reference_velocity=127,maximum_pre_safety_peak=peak,maximum_reconstructed_true_peak_4x=tp,
        maximum_reconstructed_true_peak_dbtp=20*math.log10(tp),continuous_open_sweeps=sweeps,
        human_listening_approval='pending owner and independent producer listening',audio_identical_recreation_verified=False,
        windows_daw_validation='pending owner FL Studio testing',windows_validation=dict(status='pending'),
        validation_scope='All 400 exact final payloads rendered at velocity 127 with repeated/sustained notes and full-macro chord/bass stress. OPEN endpoints/sweeps use velocity 110 where present. No historical Windows, stability or render evidence is relabelled as this revision.'
    ),indent=2)+'\n')
    print('400 exact shipping states:',len(scenes),'scenes; pre-safety peak',peak,'4x true peak',tp)

if __name__=='__main__':main()
