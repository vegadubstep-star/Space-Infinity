"""Independent original phase-only study using the existing EnsembleUnison
ratio, centre/outer weights, stereo law and source waveform. 4x synthesis,
same offline anti-alias filter, not native plugin. Static phase on note-on
only; legacy path is untouched. No waveform EQ or gain compensation,
no code/phase map from other synths.
"""
import numpy as np, csv,itertools, pathlib,sys
from scipy.signal import resample_poly
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent.parent/'tone'))
from energy_balance import shape,geometry,legacy_gain,measures
# Each optional phase map modulates only oscillator B / outer phase
# on reset. A centre unchanged for reliable pitch anchor.
variants=('legacy','b-centre-025','b-centre-05','b-note-05','b-outer-aligned','b-note-05-outer','balanced-outer-025')
def phi(variant,phase,center,pan,osc,note):
    if variant=='legacy':return phase
    if osc==0:return phase*(.5 if variant=='balanced-outer-025' and not center else 1.)
    # Statically chosen note-dependent offsets, not random per sample.
    # +/- affects stereo orientation, offset magnitude affects harmonics.
    hashv=((note*747796405+2891336453)&0xffffffff)
    parity=1 if (hashv^(hashv>>16))&1 else -1
    v=0.018+0.045*(((hashv^(hashv>>13))&65535)/65535.)
    if variant=='b-centre-025':return phase+.025
    if variant=='b-centre-05':return phase+.05
    if variant=='b-note-05':return phase+v*parity
    if variant=='b-outer-aligned':return phase if center else -phase
    if variant=='b-note-05-outer':return ((phase if center else -phase)+v*parity)
    if variant=='balanced-outer-025':return .025+(phase*.5 if not center else phase)
    raise ValueError(variant)
def run(rate,n,detune,blend,width,notes,wave,rand,case):
    sr=rate*4
    t=np.arange(round(sr*1.5),dtype=np.float64)/sr
    midi=[57] if notes==1 else ([45,52,57,60,64,67,72,76] if notes==8 else [48,55,60,64])
    out=np.zeros((len(variants),len(t),2),np.float64)
    rng=np.random.default_rng(441)
    c=1 if n%2 or n==2 else 2
    outer=n-c
    share=1 if n==1 else 1-.46*blend
    for note in midi:
        f=440*2**((note-69)/12)
        for osc in range(2):
            geom=geometry(n,osc,detune,rng,rand)
            pan2=sum(g[3]**2 for g in geom if not g[0])
            gain=1 if n==1 else legacy_gain(share,c,outer,pan2,width)
            for center,r,phase,pan,_ in geom:
                step=f*r/sr
                position=t*(f*r)+step
                weight=(share/c if center else (1-share)/max(1,outer))*gain*.5
                panning=np.array([1+pan*width,1-pan*width])*weight
                if osc==0:
                    x=shape((position+phase)%1,step,wave)
                    for k in range(len(variants)-1):
                        out[k]+=x[:,None]*panning
                    y=x if center else shape((position+phase*.5)%1,step,wave)
                    out[-1]+=y[:,None]*panning
                else:
                    vals={}
                    for k,v in enumerate(variants):
                        p=phi(v,phase,center,pan,osc,note)
                        if p not in vals:vals[p]=shape((position+p)%1,step,wave)
                        out[k]+=vals[p][:,None]*panning
    result=[]
    for k,name in enumerate(variants):
        dec=resample_poly(out[k],1,4,axis=0)
        m=measures(dec,rate,midi[0],notes)
        # Two independent windows identify onset peak/coherent beating; this
        # source is not enveloped or filtered by native processor.
        x=dec[:round(rate*.12)]
        m['onset_crest']=10*np.log10(np.max(x*x)/np.mean(x*x))
        m['onset_peak']=float(np.max(np.abs(x)))
        # Guard against comb-filtering: independent single-note fundamental
        # harmonics 1..12, including second and third (tolerance for detune).
        x=dec[round(rate*.25):]
        m0=x.mean(axis=1);w=np.hanning(len(x));p=np.abs(np.fft.rfft(m0*w))**2
        hz=np.fft.rfftfreq(len(x),1/rate);p0=max(p[hz>=20].sum(),1.e-30)
        for h in range(1,13):
            f0=440*2**((midi[0]-69)/12)*h
            # Sum entire detune spread (up to 36 cents) and Hann main lobe.
            mask=np.abs(hz-f0)<=max(4.,.025*f0)
            m['h'+str(h)]=10*np.log10(max(1.e-30,p[mask].sum()/p0)) if notes==1 else float('nan')
        result.append(dict(case=case,rate=rate,taps=n,notes=notes,wave=wave,detune=detune,blend=blend,width=width,random=rand,variant=name,**m))
    a=result[0]
    for r in result:
        r['match_db']=20*np.log10(a['rms']/r['rms'])
        r['matched_onset_peak_db']=20*np.log10(r['onset_peak']/a['onset_peak'])+r['match_db']
        for key in ['body_stereo','body_mono','high_stereo','body_side_mid','corr','crest','mono_loss','fund_mono','onset_crest']+['h'+str(h) for h in range(1,13)]:
            r[key+'_delta']=r[key]-a[key]
    return result
if __name__=='__main__':
    matrix=[]
    for n in (1,4,7,8,16):
        matrix.append((48000,n,.75,.75,.9,1,'saw',0))
    for rate,d,num,wave in itertools.product((44100,48000,96000),(0,.75,1),(1,8),('saw',)):
        matrix.append((rate,16,d,.75,.9,num,wave,0))
    for d,num in itertools.product((0,.25,.75,1),(1,4)):
        matrix.append((48000,16,d,.75,.9,num,'pulse',.5))
    for d,num in itertools.product((.25,.75,1),(4,8)):
        matrix.append((48000,16,d,1,.9,num,'saw',.5))
    matrix=list(dict.fromkeys(matrix))
    with open('phase-study.csv','w',newline='')as f:
        writer=None
        for i,c in enumerate(matrix):
            results=run(*c,i)
            if not writer:writer=csv.DictWriter(f,fieldnames=results[0].keys());writer.writeheader()
            writer.writerows(results);f.flush();print(i,c,flush=True)
