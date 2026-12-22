"""Native experiment report. Never use these numbers as a subjective listening verdict."""
import pathlib,sys,wave,json
import numpy as np
root=pathlib.Path(sys.argv[1])
def read(path):
    with wave.open(str(path),'rb') as f:
        assert f.getsampwidth()==3 and f.getnchannels()==2
        rate=f.getframerate();raw=np.frombuffer(f.readframes(f.getnframes()),dtype=np.uint8).reshape(-1,3)
    v=raw[:,0].astype(np.int32)|(raw[:,1].astype(np.int32)<<8)|(raw[:,2].astype(np.int32)<<16)
    return rate,((v^0x800000)-0x800000).reshape(-1,2)/8388608.
def rms(x):return float(np.sqrt(np.mean(x*x)))
def db(x):return float(10*np.log10(max(x,1e-30)))
def metrics(x,rate,note):
    # Same sustained time interval, both signal families. Release tail is analyzed separately.
    tone=x[rate//2:rate*2];assert rms(tone)>1e-6
    mono=tone.mean(axis=1);lr=rms(tone)
    spec=np.abs(np.fft.rfft(mono*np.hanning(len(mono))))**2;hz=np.fft.rfftfreq(len(mono),1/rate)
    positive=hz>=20;total=float(spec[positive].sum());freq=440*2**((note-69)/12)
    def band(lo,hi):return db(float(spec[(hz>=lo)&(hz<hi)].sum())/total)
    return dict(stereo_rms=lr,stereo_corr=float(np.corrcoef(tone.T)[0,1]),mono_loss_db=20*np.log10(rms(mono)/lr),
                centroid_hz=float((spec[positive]*hz[positive]).sum()/total),
                body_db=band(120,500),presence_db=band(2000,8000),fundamental_band_db=band(.94*freq,1.06*freq),
                crest_db=20*np.log10(float(abs(tone).max())/lr),peak=float(abs(x).max()),
                max_step=float(abs(np.diff(x,axis=0)).max()),tail_relative_db=20*np.log10(max(1e-15,rms(x[2*rate:]))/lr) if len(x)>2*rate else None)
rows=[]
for p in sorted(root.glob('legacy-*.wav')):
    key=p.name.removeprefix('legacy-');rate,x=read(p);r,y=read(root/('warm-'+key));assert r==rate and x.shape==y.shape
    note=int(key.split('-')[1]);a,b=metrics(x,rate,note),metrics(y,rate,note)
    delta={k:b[k]-a[k] for k in a if a[k] is not None and b[k] is not None}
    rows.append(dict(case=key,legacy=a,warm=b,delta=delta,level_match_gain_db=20*np.log10(a["stereo_rms"]/b["stereo_rms"])))
assert len(rows)==14,len(rows)
report=dict(cases=rows,warning="Native paired experiment only. Legacy/opt-in not selected or shipped. RMS match is for analysis; human listening and host playback remain mandatory.")
(root/'warm-comparison.json').write_text(json.dumps(report,indent=2,allow_nan=False))
print(json.dumps(report,indent=2,allow_nan=False))
