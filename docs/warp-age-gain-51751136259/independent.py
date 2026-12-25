import csv,hashlib,pathlib,sys,wave
import numpy as np
root=pathlib.Path(sys.argv[1]);rows=lambda p:list(csv.DictReader(p.open()))
m=rows(root/'metrics.csv'); t=rows(root/'trace-groups.csv'); p=rows(root/'parity.csv')
seen={}
for r in m:
    rate=int(r['rate']);sc=int(r['scenario']);folder=root/f"{rate}-{r['label']}"
    with wave.open(str(folder/f'render-0-8-{sc}.wav'),'rb') as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(rate,2,3,rate*6)
        h=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
    assert h==r['pcm_sha256'];seen[rate,sc,r['label']]=h
for r in p:
    rr,sc=int(r['rate']),int(r['scenario']);ix={'J':(0,5),'K':(1,4),'L':(2,3)}[r['mode']]
    assert seen[rr,sc,f"pass{ix[0]}-{r['mode']}"]==seen[rr,sc,f"pass{ix[1]}-{r['mode']}"]==r['first']==r['second']
    if r['expected']:assert r['expected']==r['first']
N=0
for r in t:
    rate=int(r['rate']);sc=int(r['scenario']);folder=root/f"{rate}-{r['label']}"
    f,=folder.glob(f'callback-trace-{rate}-{rate//375}-16-8-{sc}-0-*.csv')
    z=rows(f)
    if r['group']=='full_no_midi':z=[q for q in z if (q['active'],q['released'],q['midi_events'])==('24','16','0')]
    else:N+=len(z)
    x=np.array([float(q['milliseconds']) for q in z]);assert len(x)==int(r['n'])
    assert (x>1000/375).sum()==int(r['misses'])
    for k,v in [('mean_ms',x.mean()),('p50_ms',np.percentile(x,50)),('p95_ms',np.percentile(x,95)),('p99_ms',np.percentile(x,99)),('p999_ms',np.percentile(x,99.9)),('max_ms',x.max())]:
        assert abs(float(r[k])-v)<1e-9,(k,r,v)
c=rows(root/'coverage.csv')
for r in c:
    key=(r['rate'],r['scenario'],r['oscillator'])
    for b in c:
        if (b['rate'],b['scenario'],b['oscillator'])==key:
            assert all(r[k]==b[k] for k in r if k!='mode')
print(f'{len(m)} raw 24-bit PCM hashes, {len(p)} repeated pairs, {len(t)} independent callback groups, {N} timed callbacks verified; {len(c)} route records agree')
