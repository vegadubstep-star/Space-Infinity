"""Time-resolved dry tone dynamics of actual C16 native research renders.

No psychoacoustic roughness/aliasing or listening claims. The FFT frame energy
is a descriptive metric, not a new release threshold.
"""
import csv,hashlib,pathlib,sys
import numpy as np
from scipy.io import wavfile
BANDS=((35,120,"bass"),(120,500,"body"),(500,2000,"mid"),(2000,8000,"presence"),(8000,16000,"air"))
VARIANTS=("legacy","body-side-gentle","body-side-mid","body-side-wide","opposite-B-side","pair-flat-B","pair-alternate-B")
def db_power(x):return 10*np.log10(np.maximum(x,1e-30))
def rms(x):return np.sqrt(np.mean(x*x))
def analyze(path):
    rate,pcm=wavfile.read(path)
    if pcm.dtype!=np.int32 or pcm.ndim!=2 or pcm.shape[1]!=2:raise ValueError(path)
    a=pcm.astype(np.float64)/2**31 # scipy left justified 24-bit PCM
    # Preserve the previous native analyzer's same held interval.
    a=a[rate//2:rate*2];assert len(a)==3*rate//2 and rms(a)>1e-6
    mid=a.mean(axis=1);side=(a[:,0]-a[:,1])*.5
    length=round(rate*.10);hop=round(rate*.02)
    win=np.hanning(length)
    # One common reference per recording; AB comparison is RMS-normalized.
    m=np.lib.stride_tricks.sliding_window_view(mid,length)[::hop]
    s=np.lib.stride_tricks.sliding_window_view(side,length)[::hop]
    M=abs(np.fft.rfft(m*win,axis=1))**2
    S=abs(np.fft.rfft(s*win,axis=1))**2
    hz=np.fft.rfftfreq(length,1/rate)
    ref=np.mean((M+S)[:,hz>=20].sum(axis=1))
    values=dict(sha256=hashlib.sha256(path.read_bytes()).hexdigest(),frames=len(M),
                rms_db=float(db_power(np.mean(a*a))))
    byband={}
    for lo,hi,label in BANDS:
        where=(hz>=lo)&(hz<hi)
        em=M[:,where].sum(axis=1);es=S[:,where].sum(axis=1)
        power=em+es
        # Ratios from globally matched RMS, not per-window matched, so deep
        # rhythmic beating is visible. Ignore spectral floors in summaries.
        level=db_power(power/ref);central=db_power(em/ref)
        sides=db_power(es/np.maximum(em,1e-30))
        byband[label]=(power,em,es)
        values.update({f"{label}_absolute_db":float(db_power(np.mean(power)/ref)),
                       f"{label}_p05_db":float(np.percentile(level,5)),
                       f"{label}_p95_p05_db":float(np.percentile(level,95)-np.percentile(level,5)),
                       f"{label}_mid_p05_db":float(np.percentile(central,5)),
                       f"{label}_side_mid_median_db":float(np.median(sides)),
                       f"{label}_side_mid_p05_db":float(np.percentile(sides,5)),
                       f"{label}_side_mid_p95_db":float(np.percentile(sides,95))})
    # Time-varying brightness/body ratio, not a perceptual harshness measure.
    contrast=db_power(byband["presence"][0]/np.maximum(byband["body"][0],1e-30))
    values.update(contrast_median_db=float(np.median(contrast)),contrast_p95_p05_db=float(np.percentile(contrast,95)-np.percentile(contrast,5)))
    return rate,values

def main():
    root=pathlib.Path(sys.argv[1]);dest=pathlib.Path(sys.argv[2]);rows=[]
    for platform in ("win","mac"):
        wavs=root/f"{platform}16-evidence/realtime/warm"
        keys=[p.name.removeprefix("legacy-") for p in sorted(wavs.glob("legacy-*.wav"))]
        assert len(keys)==18
        assert {p.name for p in wavs.glob("*.wav")}=={v+"-"+k for k in keys for v in VARIANTS}
        for k in keys:
            rate,note,shape,count,oscillators,notes,blend,width,detune,random=map(int,k[:-4].split("-"))
            for v in VARIANTS:
                fs,stats=analyze(wavs/(v+"-"+k));assert rate==fs
                rows.append(dict(platform=platform,case=k,variant=v,rate=fs,note=note,shape=shape,count=count,oscillators=oscillators,notes=notes,blend=blend,width=width,detune=detune,random=random,**stats))
    assert len(rows)==252
    with dest.open("w",newline="") as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]));writer.writeheader();writer.writerows(rows)
    for platform in ("win","mac"):
        lookup={(r["case"],r["variant"]):r for r in rows if r["platform"]==platform}
        cases=[r for r in rows if r["platform"]==platform and r["variant"]=="legacy" and r["count"]==16 and r["oscillators"]==2 and r["width"]==90 and r["detune"]>=75 and r["body_absolute_db"]>-40]
        print(platform,len(cases),"dual 16+16 cases")
        fields=("body_p05_db","body_mid_p05_db","body_p95_p05_db","body_side_mid_median_db","body_side_mid_p05_db","contrast_median_db","contrast_p95_p05_db")
        print("legacy",*[f"{f}={np.median([r[f] for r in cases]):.3f}" for f in fields])
        for v in VARIANTS[1:]:
            print(v,*[f"{f}={np.median([lookup[r['case'],v][f]-r[f] for r in cases]):+.3f}" for f in fields])
        for note in (45,57,69):
            one=lookup[f"48000-{note}-0-16-1-1-75-90-75-0.wav","legacy"]
            two=lookup[f"48000-{note}-0-16-2-1-75-90-75-0.wav","legacy"]
            print(f"MIDI {note} one→two oscillator",*[f"{f} {one[f]:.3f}→{two[f]:.3f}" for f in fields])
if __name__=="__main__":main()
