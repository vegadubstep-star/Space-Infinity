"""Verify candidate payloads and attach only matching native audio evidence.

Passing these checks is not a claim of identical source audio or release
readiness. Loudness, controls, curation and the final factory selection remain
explicitly separate stages.
"""
from pathlib import Path
import argparse, hashlib, json, struct, zipfile
import numpy as np
from reconstruct_uploads import ROOT
import build as bank

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def validate(folder,audio):
    rows=json.loads((folder/'Recipes.json').read_text());ledger=json.loads((folder/'CONVERSION_LEDGER_PRIVATE.json').read_text())
    assert len(rows)==len(ledger) and 0<len(rows)<1024
    archive=folder/'Candidates.zip';archive_sha=sha(archive)
    proof=json.loads((audio/'INPUT.json').read_text()) if (audio/'INPUT.json').exists() else {}
    matching=proof.get('bank_sha256')==archive_sha and not proof.get('status','').startswith('superseded')
    measurements={r['id']:r for r in json.loads((audio/'collection-curation_1.json').read_text())} if matching and (audio/'collection-curation_1.json').exists() else {}
    missing=set();passed=0;failed=[]
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        manifest=json.loads(z.read('Bank.json'))
        assert len(manifest['presets'])==len(rows)
        for i,(row,record,entry) in enumerate(zip(rows,ledger,manifest['presets']),1):
            payload=bank.patch(row)
            assert z.read(entry['file'])==payload,(i,'payload differs from recipe')
            assert entry['sha256']==record['payload_sha256']==hashlib.sha256(payload).hexdigest(),(i,'payload hash')
            assert row['name']==record['name']==entry['name'] and row['category']==entry['category']
            table=np.fromfile(row['wavetable_file'],dtype='<f4')
            assert len(table)==64*512 and np.isfinite(table).all() and np.max(np.abs(table))<=1.000001,(i,'invalid table')
            for route in row['routes']:
                assert route['target'] in bank.INVENTORY and -1<=route['depth']<=1
            source=record['source'];file=Path(source['file'])
            if source['format']=='Korg MS-20 program block':
                data=file.read_bytes();start=2208+(source['program']-1)*2048
                assert hashlib.sha256(data[start:start+2048]).hexdigest()==source['sha256']
            else:assert sha(file)==source['sha256'],(i,'source file changed')
            # A successful core-tone render does not prove full-FX headroom.
            if i in measurements:
                measured=measurements[i];assert measured['name']==row['name']
                record['stages']['native_audio']=dict(status='core-tone pass' if measured['passed'] else 'review required',bank_sha256=archive_sha,failures=measured['failures'])
                passed+=int(measured['passed'])
                if not measured['passed']:failed.append(dict(id=i,name=row['name'],failures=measured['failures']))
            else:record['stages']['native_audio']=dict(status='pending current-payload render')
            assert record['stages']['loudness_and_headroom']['status']=='pending'
            for issue in record['limitations']:
                if issue.startswith('UNRESOLVED'):missing.add(issue)
    (folder/'CONVERSION_LEDGER_PRIVATE.json').write_text(json.dumps(ledger,indent=2)+'\n')
    return dict(candidates=len(rows),payloads_verified=len(rows),bank_sha256=archive_sha,
                source_resources_complete=sum(r['resource_complete'] for r in ledger),
                all_routes_supported=sum(r['all_routes_supported'] for r in ledger),
                current_core_audio_cases=len(measurements),current_core_audio_passes=passed,current_core_audio_failures=failed,
                missing_or_ambiguous_resources=sorted(missing),full_fx_loudness='pending',six_controls='pending',final_400_selection='pending')

def main():
    p=argparse.ArgumentParser();p.add_argument('work',type=Path);p.add_argument('--iteration',default='v4');a=p.parse_args()
    result={}
    for source in ('serum1','serum2','ms20'):
        audio=a.work/(source+'-audio-'+('v3' if source=='ms20' else a.iteration))
        result[source]=validate(a.work/(source+'-candidates'),audio)
    summary=dict(candidate_presets=sum(x['candidates'] for x in result.values()),shipping_factory_presets=400,shipping_factory_replaced=False,
                 final_bank_ready=False,groups=result,note='Reconstructed review candidates, with declared model differences and unresolved assets. Native core renders do not prove loudness or source identity.')
    (a.work/'CANDIDATE_VALIDATION_PRIVATE.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps({k:({'candidates':v['candidates'],'payloads_verified':v['payloads_verified'],'core_audio_cases':v['current_core_audio_cases'],'core_audio_passes':v['current_core_audio_passes']} if isinstance(v,dict) else v) for k,v in result.items()},indent=2))

if __name__=='__main__':main()
