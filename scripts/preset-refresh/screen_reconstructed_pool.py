"""Screen dry native voices across the released bank and reconstruction pool.

The audit's spectrum already contains square-root energy amplitudes. Compare
those vectors directly; taking another square root would conceal differences.
Scores flag review pairs, not a claim of perceptual identity or release quality.
"""
from pathlib import Path
import argparse, hashlib, json
import numpy as np
from reconstruct_uploads import ROOT

def normalised(rows,scene,field):
    v=np.asarray([r['metrics'][scene][field] for r in rows],dtype=float)
    return v/np.maximum(1e-30,np.linalg.norm(v,axis=1))[:,None]

def main():
    p=argparse.ArgumentParser();p.add_argument('work',type=Path);a=p.parse_args();w=a.work
    rows=[];catalogue=[]
    originals=[]
    for folder,first in [('original-0',1),('original-1',201)]:originals+=json.loads((w/folder/f'collection-curation_{first}.json').read_text())
    recipes=json.loads((ROOT/'native-vst3/Presets/Factory400/Recipes.json').read_text())
    for r in sorted(originals,key=lambda r:r['id']):
        if not r['passed']:continue
        recipe=recipes[r['id']-1];rows.append(r);catalogue.append(dict(group='factory',id=r['id'],name=r['name'],category=recipe['category'],resource_complete=True,all_routes_supported=True))
    groups={}
    for group in ['serum1','serum2','ms20']:
        folder=w/(group+'-candidates');audio=w/(group+'-audio-'+('v3' if group=='ms20' else 'v4'))
        inputs=json.loads((audio/'INPUT.json').read_text());expected=hashlib.sha256((folder/'Candidates.zip').read_bytes()).hexdigest()
        assert inputs['bank_sha256']==expected,(group,'stale audio input')
        reports=json.loads((audio/'collection-curation_1.json').read_text());ledger=json.loads((folder/'CONVERSION_LEDGER_PRIVATE.json').read_text())
        groups[group]=dict(expected=len(ledger),audited=len(reports),failed=sum(not r['passed'] for r in reports))
        for r in reports:
            record=ledger[r['id']-1]
            if not r['passed']:continue
            rows.append(r);catalogue.append(dict(group=group,id=r['id'],name=r['name'],category=record['category'],resource_complete=record['resource_complete'],all_routes_supported=record['all_routes_supported']))
    matrices={scene:normalised(rows,scene,'spectrum')@normalised(rows,scene,'spectrum').T for scene in ['dry','body','bright']}
    envelopes=normalised(rows,'dry','envelope');envelope=envelopes@envelopes.T
    score=.4*matrices['dry']+.25*matrices['body']+.35*matrices['bright']
    pairs=[];strict=[]
    for i,j in zip(*np.where(np.triu((score>.985)&(matrices['body']>.98)&(matrices['bright']>.99),1))):
        row=dict(a=catalogue[i],b=catalogue[j],score=float(score[i,j]),dry=float(matrices['dry'][i,j]),body=float(matrices['body'][i,j]),bright=float(matrices['bright'][i,j]),envelope=float(envelope[i,j]))
        pairs.append(row)
        if row['score']>.997 and min(row['dry'],row['body'])>.996 and row['bright']>.998 and row['envelope']>.995:strict.append(row)
    result=dict(current_audio_groups=groups,compared_voices=len(rows),pairs=sorted(pairs,key=lambda p:p['score'],reverse=True),high_similarity_pairs=sorted(strict,key=lambda p:p['score'],reverse=True),
                note='Direct cosine of amplitude spectra, with dry envelope cross-check. Review pairs are not automatically interchangeable; actual arp phrases and expression must also be considered. Missing-resource previews are never eligible on a score alone.',final_selection='pending')
    (w/'POOL_CORE_SIMILARITY_PRIVATE.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(dict(compared_voices=len(rows),review_pairs=len(pairs),high_similarity_pairs=len(strict),groups=groups),indent=2))

if __name__=='__main__':main()
