"""Separate stationary native processor quality research; not a release gate."""
import csv,json,math,os,pathlib,subprocess,wave
import numpy as np
root=pathlib.Path("native-vst3/build/SpaceInfinitySmoke_artefacts")
exes=[p.resolve() for p in root.rglob("*") if p.is_file() and p.name in {"Space Infinity Smoke","SpaceInfinitySmoke","Space Infinity Smoke.exe","SpaceInfinitySmoke.exe"}]
assert len(exes)==1, exes
out=pathlib.Path("release/native-edge-quality/warp-reference").resolve()
out.mkdir(parents=True,exist_ok=True)
for factor in (4,1):
    target=out/f"{factor}x"
    target.mkdir()
    env=os.environ.copy()
    env.update(INFINITY_WARP_REFERENCE_ONLY="1",INFINITY_EDGE_EXPERIMENT="1",INFINITY_EDGE_HQ="1",INFINITY_COMPACT_MIP="1",INFINITY_STAGE_PROFILE="0")
    for k in ("INFINITY_EDGE_PREVIOUS","INFINITY_EDGE_LOOKUP_PREVIOUS","INFINITY_COMPACT_VECTOR_PREVIOUS","INFINITY_COMPACT_WIDE_PREVIOUS","INFINITY_COMPACT_MIXED_PREVIOUS","INFINITY_RAW_TRIANGLE_PREVIOUS","INFINITY_TRIANGLE_VECTOR_PREVIOUS"):
        env.pop(k,None)
    subprocess.run([str(exes[0]),"--rate-architecture-0928",str(target),str(factor)],env=env,check=True)
    assert len(list((target/"warp-reference").glob("*.wav")))==84*(2 if factor==4 else 1)
def db(x):
    return 10*math.log10(max(float(x),1e-30))
def metrics(path,f0):
    with wave.open(str(path),"rb") as f:
        r=f.getframerate()
        assert f.getsampwidth()==3 and f.getnchannels()==2
        q=np.frombuffer(f.readframes(f.getnframes()),dtype=np.uint8).reshape(-1,3).astype(np.int32)
        x=(q[:,0]|q[:,1]<<8|q[:,2]<<16)
        x=((x^0x800000)-0x800000).reshape(-1,2)/8388608.
    assert len(x)>=r and np.isfinite(x).all()
    x=x[-r:]
    rms=float(np.mean(x*x));assert rms>1e-16
    p=np.sum(abs(np.fft.rfft(x*np.hanning(r)[:,None],axis=0))**2,axis=1)
    hz=np.arange(len(p))
    band=(hz>=20)&(hz<=20000)
    harmonic=np.zeros(len(p),dtype=bool)
    powers=[]
    for h in range(1, int(20000/f0)+1):
        bins=abs(hz-h*f0)<=2
        harmonic|=bins
        powers.append(float(p[bins].sum()))
    # Fundamental may be suppressed by modulation or filtering. Record
    # both absolute normalized power to total in-band and relative harmonic
    # values, not only a dBc ratio. Coincident folded harmonics are invisible.
    total=float(p[band].sum());assert total>1e-16
    harmonic_power=float(p[band&harmonic].sum())
    nonharmonic=float(p[band&~harmonic].sum())
    bands=[(20,120),(120,500),(500,2000),(2000,8000),(8000,16000),(16000,20001)]
    # Locate strongest in-band bin, and maximum near expected spacing
    # (may be suppressed by sub-FM). Do not call all residual energy alias.
    dominant_bin=int(np.argmax(np.where(band,p,0.)))
    near=(hz>=max(20,f0-10))&(hz<=f0+10)
    spacing_bin=int(np.argmax(np.where(near,p,0.)))
    peak=float(np.max(abs(x)))
    l,rr=x.T
    corr=float(np.dot(l,rr)/(max(1e-30,np.dot(l,l)*np.dot(rr,rr))**.5))
    return dict(rms_dbfs=db(rms),peak_dbfs=db(peak*peak),crest_db=db(peak*peak/rms),stereo_corr=corr,
        max_sample_step=float(np.max(abs(np.diff(x,axis=0)))),dominant_bin_hz=dominant_bin,spacing_peak_bin_hz=spacing_bin,spacing_peak_relative_db=db(p[spacing_bin]/total),
        nonharmonic_relative_db=db(nonharmonic/max(harmonic_power,1e-30)),
        **{f"band_{a}_{b}_relative_db":db(p[(hz>=a)&(hz<b)].sum()/total) for a,b in bands}),powers,total
rows=[];harmonics=[]
for note in (57,69,81):
 for shape in (0,37):
  for clean in (0,1):
   for test in range(7):
    f0=440*2**((note-69)/12)
    if test==4:f0/=2
    for factor,rate in ((4,96000),(4,48000),(1,48000)):
      path=out/f"{factor}x"/"warp-reference"/f"probe-{rate}-{note}-{shape}-{clean}-{test}.wav"
      m,p,total=metrics(path,f0)
      row=dict(note=note,shape=shape,clean=clean,probe=test,factor=factor,rate=rate,nominal_spacing_hz=f0,**m);rows.append(row)
      for h,power in enumerate(p,1):
       harmonics.append(dict(note=note,shape=shape,clean=clean,probe=test,factor=factor,rate=rate,harmonic=h,hz=f0*h,relative_inband_db=db(power/total),relative_fundamental_db=db(power/max(p[0],1e-30))))
def save(filename,rows):
    with (out/filename).open("w",newline="") as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
save("warp-reference-metrics.csv",rows)
save("warp-reference-harmonics.csv",harmonics)
(out/"limitations.json").write_text(json.dumps({"probes":{"0":"plain","1":"oscillator A FM, sine B octave+1 audibly mixed","2":"mirror","3":"PWM","4":"sub-FM half-frequency spacing; sub inaudible","5":"filter 1 and nonlinear analogue lab (engineMode=0)","6":"filter 4 and nonlinear analogue lab (engineMode=0)"},
 "limitations":["Stationary isolated single notes only; no claim on layered chords, moving warp/phase discontinuities, high unison or listening.","96k-host 4x is actual higher-rate legacy reference, not alias-free ideal; 48k-host 4x and 1x HQ compared within same 20k band; coincident alias folds are not separated from true harmonic bins.","No EQ, amplitude normalization of recorded WAV, or gates relaxed. Metrics normalized only for explicit spectral comparison; RMS and crest separately retained.","Cannot equate lower alias metric with warmth or subjective equivalence. Phase and sample alignment across rates not used; no audio null claimed."],
 "row_count":len(rows),"harmonic_row_count":len(harmonics)},indent=2))
print(f"Warp/nonlinear research: {len(rows)} actual WAV metrics, {len(harmonics)} harmonic rows; no release claim")
