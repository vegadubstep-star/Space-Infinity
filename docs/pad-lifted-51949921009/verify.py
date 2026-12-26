"""Independent verification of native ZIP against prior 3327 captured report."""
import csv,hashlib,io,json,math,statistics,sys,wave,zipfile
from pathlib import Path
z=zipfile.ZipFile(sys.argv[1])
assert z.testzip() is None
root='native-edge-quality/pad-lifted/'
def read(p):return z.read(root+p)
def txt(p):return read(p).decode().replace('\r\n','\n')
def csvrows(p):return list(csv.DictReader(io.StringIO(txt(p))))
report=json.loads(txt('report.json'))
prior=json.loads(Path(sys.argv[2]).read_text())
raw={};verified=[]
for pi,mode in enumerate((3327,7423,23807,23807,7423,3327,7423,23807)):
    folder=f'pass{pi}-mode{mode}/'
    rows=csvrows(folder+'summary.csv')
    assert len(rows)==6
    for r in rows:
        c=int(r['case']);p=folder+f'pad-{c}'
        assert int(r['mode'])==mode
        f=read(p+'-host.f32');sha=hashlib.sha256(f).hexdigest()
        assert sha==txt(p+'-float-sha.txt').strip()
        with wave.open(io.BytesIO(read(p+'.wav'))) as w:
            fmt=[w.getframerate(),w.getnchannels(),w.getsampwidth(),w.getnframes()]
            assert fmt[1:3]==[2,3] and len(f)==8*fmt[3]
            pcm=hashlib.sha256(w.readframes(w.getnframes())).hexdigest()
        h=dict(format=fmt,pcm=pcm,float=sha,input=txt(p+'-input.txt'),phase_control=txt(p+'-phase-control-hash.txt').strip())
        for ref in (next(x for x in report['parity'] if x['case']==c and x['pass']==pi),next(x for x in prior['parity'] if x['case']==c and x['mode']==3327 and not x['count'])):
            assert all(ref[k]==v for k,v in h.items()),(pi,c,h,ref)
        tr=csvrows(p+'-trace.csv')
        assert len(tr)==int(r['callbacks']) and [int(x['index']) for x in tr]==list(range(len(tr)))
        full=[x for x in tr if int(x['active'])==24 and int(x['released'])==16 and int(x['midi_events'])==0]
        assert len(full)==int(r['full_no_midi'])>10
        for t,key in ((tr,'misses'),(full,'full_misses')):
            assert sum(float(x['milliseconds'])>float(x['deadline_ms']) for x in t)==int(r[key])
        assert all(int(r[k])==0 for k in ('new_calls','new_bytes','delete_calls','worker_new','worker_bytes','worker_delete','tile_invariant_failures','packet_restarts','lifted_restarts'))
        assert int(r['peak_active'])==int(r['peak_released'])==24
        assert int(r['accepted'])==int(r['caller_claimed'])+int(r['worker_done'])
        assert int(r['duplicates'])==int(r['worker_cancelled'])
        assert int(r['compact_tiles'])>0 and int(r['compact_full_frames'])>0
        if mode!=3327:
            assert int(r['special_tiles'])>0 and int(r['special_full_frames'])>0
            if c==0:assert int(r['special_sparse_tiles'])>0
        if mode==23807:assert int(r['lifted_tiles'])==int(r['special_tiles'])>0 and int(r['lifted_ages'])>0
        else:assert int(r['lifted_ages'])==0
        if pi<6:raw.setdefault((mode,c),[]).extend(tr)
        verified.append({'pass':pi,'case':c,'mode':mode,'count':pi>=6,**h})
for s in report['summary']:
    t=raw[(s['mode'],s['case'])]
    if s['group']!='all':t=[x for x in t if int(x['active'])==24 and int(x['released'])==16 and int(x['midi_events'])==0]
    v=sorted(float(x['milliseconds']) for x in t);d=float(t[0]['deadline_ms'])
    assert len(v)==s['callbacks'] and sum(x>d for x in v)==s['misses']
    vals={'mean':statistics.mean(v),'max':v[-1],'deadline':d}
    for k,p in [('p50',.5),('p95',.95),('p99',.99),('p999',.999)]:vals[k]=v[math.ceil(len(v)*p)-1]
    vals.update(p999_slack=d-vals['p999'],worst_slack=d-vals['max'])
    assert all(math.isclose(s[k],x,abs_tol=1e-10,rel_tol=1e-10) for k,x in vals.items()),(s,vals)
for pi,mode in ((6,7423),(7,23807)):
    rows=csvrows(f'pass{pi}-mode{mode}/summary.csv')
    for k,v in report['coverage'][str(mode)].items():assert sum(int(x[k]) for x in rows)==v
    for k in ('physical_cached','physical_dynamic','physical_warp','custom_cached','custom_dynamic','custom_warp','legacy_raw','legacy_custom','legacy_band','tile_frames','tile_note_samples','tile_full_frames','tile_fallback_frames'):
        assert report['coverage'][str(mode)][k]==prior['coverage'][k]
print(json.dumps({'archive_sha256':hashlib.sha256(Path(sys.argv[1]).read_bytes()).hexdigest(),'zip_members':len(z.namelist()),'verified':len(verified),'pooled':len(report['summary']),'platform':report['platform'],'processor':report['processor'],'coverage':report['coverage']},indent=2))
