"""Independent raw verification of W research artifact and exact prior packet/route evidence."""
import pathlib,sys,csv,wave,hashlib,collections,numpy as np,zipfile
z=pathlib.Path(sys.argv[1]);root=pathlib.Path(sys.argv[2]);prior=pathlib.Path(sys.argv[3])
assert z.stat().st_size==198298485 and hashlib.file_digest(z.open('rb'),'sha256').hexdigest()=='e1dd6a33e27d403730c62c772063e3f62e93ba6437f1ba27ccf602c7a9c0b78d'
with zipfile.ZipFile(z) as f:assert f.testzip() is None
def read(p):return list(csv.DictReader(p.open(newline='')))
def key(r):return (r['suite'],int(r['rate']),int(r['scenario']))
par={key(r):r for r in read(root/'parity.csv')};prev={key(r):r for r in read(prior/'parity.csv')}
assert len(par)==len(prev)==22
pool=collections.defaultdict(list);timed=counted=pcm=0
native=read(root/'native-counts.csv');pack=read(root/'packet-coverage.csv');old=read(prior/'native-counts.csv')
assert len(native)==528 and len(pack)==44
oldkeys={(key(r),r['category'],r['values']) for r in old if r['mode']=='V'}
for r in native:assert (key(r),r['category'],r['values']) in oldkeys
for p in pack:
 n=[x for x in native if key(x)==key(p) and x['mode']==p['mode']]
 get=lambda cat:tuple(map(int,next(x['values'] for x in n if x['category']==cat).split(',')))
 g=get('QA_AGE_GAIN_COUNTS');f=get('QA_AGE_ONSET_FILTER_COUNTS');d=get('QA_DRAIN_COUNTS');assert g[:4]==f[:4]
 assert tuple(int(p[x]) for x in ('visits','starts','startup','valid','steals'))==((*g[:4],d[0]) if p['mode']=='W' else (0,0,0,0,0))
for host in (48000,96000):
 for suite in ('original','negative'):
  expected=(46,44,51,52,53,54,55,56,57,58) if suite=='original' else (54,)
  for tag in ('pass0-V','pass1-W','pass2-W','pass3-V','count-V','count-W'):
   folder=root/f'{host}-{suite}-{tag}';count=tag.startswith('count');mode=tag[-1]
   cb=read(folder/'callbacks.csv');assert {int(r['scenario']) for r in cb}==set(expected) and len(cb)==len(expected)
   log=(folder/'native-run.log').read_text().splitlines()
   for r in cb:
    sc=int(r['scenario']);k=(suite,host,sc)
    for a,b in dict(rate=host,block=host//375,voices=16,notes=8,callbacks=2250,peak_active=24,new_calls=0,new_bytes=0,delete_calls=0).items():assert int(r[a])==b
    assert (int(r['peak_released']),int(r['final_active']),int(r['final_released']))==((16,24,16) if sc<56 else (24,0,0))
    assert f'QA_AGE_PACKET_MODE,{sc},{int(mode=="W")}' in log
    q,=folder.glob(f'callback-trace-{host}-{host//375}-16-8-{sc}-0-*.csv');t=read(q);assert len(t)==2250
    assert sum(float(x['milliseconds'])>float(x['deadline_ms']) for x in t)==int(r['misses'])
    if count:
     counted+=len(t)
     for x in native:
      if key(x)==k and x['mode']==mode:assert f"{x['category']},{sc},{x['values']}" in log
     p=next(x for x in pack if key(x)==k and x['mode']==mode)
     assert 'QA_AGE_PACKET_COUNTS,'+str(sc)+','+','.join(p[x] for x in ('visits','starts','startup','valid','steals')) in log
     pi=next(x for x in read(prior/'pitch-coverage.csv') if key(x)==k and x['mode']=='V')
     assert 'QA_PITCH_COUNTS,'+str(sc)+','+','.join(pi[x] for x in ('pitch_diff','shared','prepared','unknown_gate','qualified')) in log
     continue
    timed+=len(t);pool[(*k,mode)]+=t
    with wave.open(str(folder/f'render-0-8-{sc}.wav'),'rb') as w:
     assert (w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes())==(host,2,3,host*6)
     h=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
    p=par[k];assert h==p['expected']==prev[k]['V1']==p[('V0','W1','W2','V3')[int(tag[4])]] and p['exact']=='True';pcm+=1
assert (timed,counted,pcm)==(198000,99000,88)
for p in read(root/'pooled.csv'):
 q=pool[(*key(p),p['mode'])]
 if p['group']=='full_no_midi':q=[r for r in q if (r['active'],r['released'],r['midi_events'])==('24','16','0')]
 w=np.array([float(r['milliseconds']) for r in q]);assert len(w)==int(p['n'])
 for k,v in dict(mean_ms=w.mean(),p50_ms=np.percentile(w,50),p95_ms=np.percentile(w,95),p99_ms=np.percentile(w,99),p999_ms=np.percentile(w,99.9),max_ms=w.max(),misses=(w>1000/375).sum()).items():assert abs(float(p[k])-v)<1e-8,(p,k,v)
print('Independent verified 198000 timed, 99000 counted, 88 prior-exact PCM, 528 native, 44 packet records and pooled timing.')
