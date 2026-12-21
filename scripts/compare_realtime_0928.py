"""Compare actual same-run native processor callbacks and audio. Report, do not hide, overloads."""
import csv, json, pathlib, sys, wave
import numpy as np
root=pathlib.Path(sys.argv[1])
def load(kind):
    rows=list(csv.DictReader(open(root/kind/'callbacks.csv',newline='')))
    keys=['rate','block','voices','notes','scenario','wave','detune']
    # selected longer listening renders duplicate a few keys; retain both by order
    return rows,keys
base,keys=load('before')
new,_=load('after')
assert len(base)==len(new) and len(base)>500, (len(base),len(new))
comparisons=[]
for a,b in zip(base,new):
    assert all(a[k]==b[k] for k in keys), (a,b)
    comparisons.append({**{k:a[k] for k in keys},
        'before_p99_ms':float(a['p99_ms']),'after_p99_ms':float(b['p99_ms']),
        'before_max_ms':float(a['max_ms']),'after_max_ms':float(b['max_ms']),
        'deadline_ms':float(b['deadline_ms']),'before_misses':int(a['misses']),
        'after_misses':int(b['misses']),'after_callbacks':int(b['callbacks']),
        'before_rms':float(a['rms']),'after_rms':float(b['rms']),
        'before_correlation':float(a['correlation']),'after_correlation':float(b['correlation']),
        'before_max_step':float(a['max_step']),'after_max_step':float(b['max_step'])})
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
report=dict(cases=len(comparisons),before_deadline_misses=sum(r['before_misses'] for r in comparisons),
 after_deadline_misses=sum(r['after_misses'] for r in comparisons),
 after_failed_cases=sum(r['after_misses']>0 for r in comparisons),rows=comparisons,audio=audio,
 note="Same CI runner sequential measurement; scheduler noise and machine differences remain. WAV level matching is RMS-only; subjective listening and FL Studio callback checks must be performed by a human. No claim of commercial readiness.")
(root/'comparison.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k not in ('rows','audio')},indent=2))
