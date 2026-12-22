"""Compare actual same-run native processor callbacks and audio. Report, do not hide, overloads."""
import csv, json, pathlib, sys, wave, statistics
import numpy as np
root=pathlib.Path(sys.argv[1])
targeted='--targeted' in sys.argv[2:]
def load(kind):
    rows=list(csv.DictReader(open(root/kind/'callbacks.csv',newline='')))
    keys=['rate','block','voices','notes','scenario','wave','detune']
    # selected longer listening renders duplicate a few keys; retain both by order
    return rows,keys
base,keys=load('before')
new,_=load('after')
assert len(base)==len(new) and len(base)>(100 if targeted else 500), (len(base),len(new))
comparisons=[]
for a,b in zip(base,new):
    assert all(a[k]==b[k] for k in keys), (a,b)
    comparisons.append({**{k:a[k] for k in keys},
        'before_mean_ms':float(a['mean_ms']),'after_mean_ms':float(b['mean_ms']),
        'before_p50_ms':float(a['p50_ms']),'after_p50_ms':float(b['p50_ms']),
        'before_p95_ms':float(a['p95_ms']),'after_p95_ms':float(b['p95_ms']),
        'before_p99_ms':float(a['p99_ms']),'after_p99_ms':float(b['p99_ms']),
        'before_p999_ms':float(a['p999_ms']),'after_p999_ms':float(b['p999_ms']),
        'before_max_ms':float(a['max_ms']),'after_max_ms':float(b['max_ms']),
        **{f'{kind}_{key}':float(row[key]) for kind,row in [('before',a),('after',b)] for key in ('p999_slack_ms','worst_slack_ms')},
        'deadline_ms':float(b['deadline_ms']),'before_misses':int(a['misses']),
        'after_misses':int(b['misses']),'after_callbacks':int(b['callbacks']),
        'before_peak_active':int(a['peak_active']),'after_peak_active':int(b['peak_active']),
        'before_peak_released':int(a['peak_released']),'after_peak_released':int(b['peak_released']),
        'before_final_active':int(a['final_active']),'after_final_active':int(b['final_active']),
        'before_rms':float(a['rms']),'after_rms':float(b['rms']),
        'before_correlation':float(a['correlation']),'after_correlation':float(b['correlation']),
        'before_max_step':float(a['max_step']),'after_max_step':float(b['max_step']),
        **{f'{kind}_{key}':int(row[key]) for kind,row in [('before',a),('after',b)] for key in ('new_calls','new_bytes','delete_calls')}})
def read_wav(path):
    with wave.open(str(path),'rb') as f:
        assert f.getsampwidth()==3 and f.getnchannels()==2
        rate=f.getframerate();raw=np.frombuffer(f.readframes(f.getnframes()),dtype=np.uint8).reshape(-1,3)
    value=raw[:,0].astype(np.int32)|(raw[:,1].astype(np.int32)<<8)|(raw[:,2].astype(np.int32)<<16)
    value=(value^0x800000)-0x800000
    return rate,value.reshape(-1,2).astype(np.float64)/8388608
audio=[]
for p in sorted((root/'before').glob('*.wav')):
    rate,x=read_wav(p);rate2,y=read_wav(root/'after'/p.name)
    assert rate==rate2 and x.shape==y.shape
    rms=lambda a:np.sqrt(np.mean(a*a))
    before=rms(x);after=rms(y);gain=before/max(1.e-12,after)
    matched=y*gain
    def band(a):
        spec=np.abs(np.fft.rfft(a*np.hanning(len(a))[:,None],axis=0))**2
        hz=np.fft.rfftfreq(len(a),1/rate)
        return [float(10*np.log10(max(1.e-30,np.sum(spec[(hz>=lo)&(hz<hi)])))) for lo,hi in [(20,120),(120,500),(500,2000),(2000,8000),(8000,min(rate/2,20000))]]
    audio.append(dict(file=p.name,before_rms=before,after_rms=after,match_gain_db=float(20*np.log10(gain)),
        level_matched_error=float(rms(x-matched)), spectral_band_delta_db=list(np.array(band(matched))-np.array(band(x))),
        before_stereo_corr=float(np.corrcoef(x.T)[0,1]),after_stereo_corr=float(np.corrcoef(y.T)[0,1])))
assert audio
def tone_metrics(rate,data,note):
    data=data[-rate:]
    mono=data.mean(axis=1)
    rms=float(np.sqrt(np.mean(data*data)))
    assert rms>1e-6, "Silent isolated tone"
    spec=np.abs(np.fft.rfft(mono*np.hanning(len(mono))))**2
    hz=np.fft.rfftfreq(len(mono),1/rate)
    expected=440*2**((note-69)/12)
    region=np.flatnonzero((hz>=expected*.97)&(hz<=expected*1.03))
    fund=float(hz[region[np.argmax(spec[region])]])
    harmonics=np.zeros(len(hz),dtype=bool)
    for h in range(1,int((rate/2)/expected)+1):
        harmonics|=np.abs(hz-expected*h)<=max(3,expected*h*.002)
    positive=hz>=20
    total=float(np.sum(spec[positive]))
    def db(frac):return float(10*np.log10(max(1e-30,frac)))
    def band(lo,hi):return db(float(np.sum(spec[(hz>=lo)&(hz<hi)]))/max(1e-30,total))
    return dict(rms=rms, peak=float(np.max(np.abs(data))),fundamental_hz=fund,
        centroid_hz=float(np.sum(hz[positive]*spec[positive])/max(1e-30,total)),
        off_harmonic_db=db(float(np.sum(spec[positive&~harmonics]))/max(1e-30,total)),
        body_db=band(120,500),presence_db=band(2000,8000),air_db=band(8000,min(rate/2,20000)))
tone=[]
tone_files=sorted((root/'before'/'tone').glob('*.wav'))
assert len(tone_files)==(0 if targeted else 108),len(tone_files)
for p in tone_files:
    _,rate,note,shape,mode=p.stem.split('-')
    rate0,x=read_wav(p);rate1,y=read_wav(root/'after'/'tone'/p.name)
    assert rate0==rate1==int(rate) and x.shape==y.shape
    a,b=tone_metrics(rate0,x,int(note)),tone_metrics(rate1,y,int(note))
    tone.append(dict(file=p.name,mode=int(mode),shape=int(shape),note=int(note),before=a,after=b))
report=dict(targeted=targeted,cases=len(comparisons),before_deadline_misses=sum(r['before_misses'] for r in comparisons),
 after_deadline_misses=sum(r['after_misses'] for r in comparisons),
 after_failed_cases=sum(r['after_misses']>0 for r in comparisons),rows=comparisons,audio=audio,tone=tone,
 median_paired_p99_improvement_percent=statistics.median(100*(1-r['after_p99_ms']/max(r['before_p99_ms'],1e-9)) for r in comparisons),
 allocation_totals={f'{kind}_{key}':sum(r[f'{kind}_{key}'] for r in comparisons)
                    for kind in ('before','after') for key in ('new_calls','new_bytes','delete_calls')},
 paced_host={kind:list(csv.DictReader(open(root/kind/'paced-host.csv',newline=''))) for kind in ('before','after')},
 tail_windows={kind:list(csv.DictReader(open(root/kind/'tail-windows.csv',newline=''))) for kind in ('before','after')},
 measured_processes={kind:json.loads((root/kind/'process-memory.json').read_text())
                     for kind in ('before','after')},
 note="Same CI runner sequential measurement; scheduler noise and machine differences remain. WAV level matching is RMS-only; subjective listening and FL Studio callback checks must be performed by a human. C++ new/delete counts only; direct malloc/realloc or OS allocations are not traced. Process RSS sampled externally. No claim of commercial readiness.")
assert all(len(rows)==3 for rows in report["paced_host"].values())
assert all(len(rows)==15 for rows in report["tail_windows"].values())
(root/'comparison.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k not in ('rows','audio','tone')},indent=2))

