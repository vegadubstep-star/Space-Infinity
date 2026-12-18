"""Validate the actual dry/register/CPU renders of every sequential bank."""
import hashlib,json,sys,statistics,zipfile
from pathlib import Path
qa=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
bank=Path(sys.argv[3])
stages=[('original-0926',qa/'Factory-0926-Original.zip'),('pass-1',qa/'Factory-0927-Pass-1.zip'),('pass-2',qa/'Factory-0927-Pass-2.zip'),('pass-3',bank)]
rend={}
for key,path in stages:
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        m=json.loads(z.read('Bank.json'))
        assert len(m['presets'])==119
        hashes={r['name']:r['sha256'] for r in m['presets']}
        assert len(hashes)==119 and all(hashlib.sha256(z.read(r['file'])).hexdigest()==r['sha256'] for r in m['presets'])
    p=qa/key/'collection-premium-dry_1.json'
    rows=json.loads(p.read_text());assert len(rows)==119
    rows={r['name']:r for r in rows};assert set(rows)==set(hashes)
    for n,r in rows.items():
        a=r['metrics'];assert r['passed'] and a['native_input_sha256']==hashes[n],(key,n,r)
        assert {'low','mid','high','wet_mid'} <= a.keys(),(key,n)
    rend[key]=rows
    (out/(key+'-register-audit.json')).write_bytes(p.read_bytes())
with zipfile.ZipFile(bank) as z:
    changes=[json.loads(z.read(f'Documentation/Refinement-Pass-{i}.json')) for i in (1,2,3)]
    for rows in changes:assert len(rows)==119 and {r['name'] for r in rows}==set(rend['pass-3'])
    changed=[sum(bool(r['changed_parameters']) for r in rows) for rows in changes]
    reduced=[r['name'] for r in changes[0] if any('Unison' in k and v[1]<v[0] for k,v in r['changed_parameters'].items())]
keys=list(rend)
def cpu(k,n):
    m=rend[k][n]['metrics'];return m.get('chord',m['mid'])['mean_callback_realtime_pct']
report={'passes':[{'stage':k,'native_presets_passed':len(rend[k]),'median_phrase_cpu_pct':statistics.median(cpu(k,n) for n in rend[k])} for k in keys],
    'patches_parameter_refined':changed,'reduced_unison_patch_count':len(reduced),
    'reduced_unison_median_cpu_pct':{k:statistics.median(cpu(k,n) for n in reduced) for k in keys} if reduced else {},
    'subjective_listening':'not performed'}
(out/'Three-Pass-Audit-Summary.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
