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
    ss=np.abs(np.fft.rfft((tone[:,0]-tone[:,1])*.5*np.hanning(len(mono))))**2
    side_mid={f"side_mid_{lo}_{hi}_db":db(float(ss[(hz>=lo)&(hz<hi)].sum())/max(1e-30,float(spec[(hz>=lo)&(hz<hi)].sum()))) for lo,hi in ((120,500),(500,2000),(2000,5000),(5000,10000))}
    return dict(**side_mid,stereo_rms=lr,stereo_corr=float(np.corrcoef(tone.T)[0,1]),mono_loss_db=20*np.log10(rms(mono)/lr),
                centroid_hz=float((spec[positive]*hz[positive]).sum()/total),
                body_db=band(120,500),presence_db=band(2000,8000),fundamental_band_db=band(.94*freq,1.06*freq),
                crest_db=20*np.log10(float(abs(tone).max())/lr),peak=float(abs(x).max()),
                max_step=float(abs(np.diff(x,axis=0)).max()),tail_relative_db=20*np.log10(max(1e-15,rms(x[2*rate:]))/lr) if len(x)>2*rate else None)
def harmonic_band_deltas(x,y,rate,note,notes):
    if notes!=1:return None
    # Measure detuned energy within a bounded harmonic neighborhood, avoiding
    # overlap. Fixed offsets can cause a comb notch even when centroid/width
    # appear improved; report these individual harmonic bands explicitly.
    a=x[-rate:].mean(axis=1);b=y[-rate:].mean(axis=1)
    window=np.hanning(rate);sa=abs(np.fft.rfft(a*window))**2;sb=abs(np.fft.rfft(b*window))**2
    hz=np.fft.rfftfreq(rate,1/rate);fund=440*2**((note-69)/12)
    values=[]
    for h in range(1,31):
        centre=fund*h
        if centre>=rate/2:break
        region=abs(hz-centre)<min(fund*.42,max(4,centre*.018))
        values.append(db(float(sb[region].sum())/max(1e-30,float(sa[region].sum()))))
    return values
# Mirror the exact independent source cases in WarmEnsembleSmoke.h; do not
# accept shorter or accidentally duplicated fixture grids.
def key(rate,note,shape,count,oscillators,notes,blend,width=90,detune=75,random=0):
    return '-'.join(map(str,(rate,note,shape,count,oscillators,notes,blend,width,detune,random)))+'.wav'
expected=set()
for note in (45,57,69):
    for oscillators in (1,2):expected.add(key(48000,note,0,16,oscillators,1,75))
for shape in (1,37):expected.add(key(48000,57,shape,16,2,1,75))
for count in (8,12):expected.add(key(48000,57,0,count,2,1,75))
for blend in (0,100):expected.add(key(48000,57,0,16,2,1,blend))
for rate in (44100,96000):expected.add(key(rate,45,0,16,2,8,75))
expected.update((key(48000,57,0,16,2,1,75,0),
                 key(48000,57,0,16,2,1,75,90,0),
                 key(48000,57,0,16,2,1,75,90,100),
                 key(48000,57,0,16,2,1,75,90,75,50)))
variants=('body-side-gentle','body-side-wide','body-side-mid','opposite-B-side','pair-flat-B','pair-alternate-B')
assert len(expected)==18, len(expected)
expected_wavs={v+'-'+k for v in ('legacy',)+variants for k in expected}
actual_wavs={p.name for p in root.glob('*.wav')}
assert actual_wavs==expected_wavs,dict(missing=sorted(expected_wavs-actual_wavs),unexpected=sorted(actual_wavs-expected_wavs))
rows=[]
for p in sorted(root.glob('legacy-*.wav')):
    key=p.name.removeprefix('legacy-');rate,x=read(p)
    parts=key.removesuffix('.wav').split('-')
    assert len(parts)==10,parts
    _,note,shape,count,oscillators,notes,blend,width,detune,random=map(int,parts)
    a=metrics(x,rate,note)
    for variant in variants:
        r,y=read(root/(variant+'-'+key));assert r==rate and x.shape==y.shape
        b=metrics(y,rate,note)
        delta={k:b[k]-a[k] for k in a if a[k] is not None and b[k] is not None}
        gain=a["stereo_rms"]/b["stereo_rms"]
        harmonic=harmonic_band_deltas(x,y*gain,rate,note,notes)
        rows.append(dict(case=key,variant=variant,rate=rate,note=note,shape=shape,count=count,oscillators=oscillators,notes=notes,blend=blend,width=width,detune=detune,random=random,
                         legacy=a,experiment=b,delta=delta,level_match_gain_db=20*np.log10(gain),
                         harmonic_band_deltas_db=harmonic,worst_harmonic_band_delta_db=min(harmonic) if harmonic else None))
assert len(rows)==len(expected)*len(variants)==108,len(rows)
report=dict(cases=rows,warning="Native experimental pan geometries only; original weights, pitch, phase, and exact zero-detune guard. Measure frequency-specific side/mid ratio without forcing stereo or EQ. No production selection or subjective listening claim. RMS matched. Both oscillators follow exact same shape.")
(root/'warm-comparison.json').write_text(json.dumps(report,indent=2,allow_nan=False))
print(json.dumps(report,indent=2,allow_nan=False))
