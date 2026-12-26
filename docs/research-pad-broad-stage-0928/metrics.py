"""Analyze the age-aligned high-rate stereo files from the two local grids.
The analysis decimator is not the production JUCE decimator."""
import csv,sys
import numpy as np
from scipy.signal import resample_poly
from pathlib import Path
from collections import defaultdict
from statistics import median
def db(x):return 20*np.log10(max(float(x),1e-300))
def rms(x):return np.sqrt(np.mean(x*x))
def analyze(p,ref,candidate,rate):
    a=np.fromfile(ref,dtype='<f4').reshape(-1,2).astype(float)
    b=np.fromfile(candidate,dtype='<f4').reshape(-1,2).astype(float)
    assert a.shape==b.shape and np.isfinite(a).all() and np.isfinite(b).all()
    s=1/np.sqrt(2)
    x=resample_poly(a,1,4,axis=0,window=('kaiser',12))
    y=resample_poly(b,1,4,axis=0,window=('kaiser',12))
    e=y-x
    f=np.fft.rfftfreq(len(x),1/rate)
    def bands(q):
        X=np.fft.rfft(np.mean(q,axis=1)*np.hanning(len(q)))
        return [db(np.linalg.norm(X[(f>=l)&(f<h)])) for l,h in [(20,200),(200,2000),(2000,8000),(8000,16000),(16000,min(20000,rate/2))]]
    return [db(rms(e)/rms(x)),np.max(np.abs(e)),db(rms(y)/rms(x)),db(rms(y.mean(1))/rms(x.mean(1))),np.corrcoef(y.T)[0,1]-np.corrcoef(x.T)[0,1],np.max(np.abs(np.diff(y,axis=0)))-np.max(np.abs(np.diff(x,axis=0))),*np.subtract(bands(y),bands(x))]
def run(log,out,stage):
    rows=defaultdict(lambda:defaultdict(list));counts=defaultdict(set)
    for name,i,route,t,n in csv.reader(open(log)):
        rows[name][int(route)].append(float(t));counts[name,int(route)].add(int(n))
    def paths(name,route):
        if stage:return name+'-0.f32',name+'-'+str(route)+'.f32'
        return name+'-ref.f32',name+'-'+{1:'bank',2:'low',3:'comp',4:'spline'}[route]+'.f32'
    with open(out,'w') as h:
        w=csv.writer(h);w.writerow(['case','route','baseline_median_ms','candidate_median_ms','saving_pct','baseline_calls','candidate_calls','common_band_error_db_relative','max_abs_error','rms_delta_db','mono_delta_db','stereo_corr_delta','max_step_delta','20_200_delta_db','200_2000_delta_db','2_8k_delta_db','8_16k_delta_db','16_20k_delta_db'])
        for name,rs in rows.items():
            if len(rs[0])!=2:raise ValueError(name)
            rate=int(name.split('-')[1 if stage else 0])
            for route in sorted(rs):
                if route==0:continue
                assert len(rs[route])==2
                assert len(counts[name,0])==len(counts[name,route])==1
                a,b=paths(name,route)
                y=analyze(name,a,b,rate)
                w.writerow([name,route,median(rs[0]),median(rs[route]),100*(1-median(rs[route])/median(rs[0])),next(iter(counts[name,0])),next(iter(counts[name,route])),*y])
if __name__=='__main__':
    run('stage-grid.log','stage-metrics.csv',True)
    run('grid-corrected.csv','source-metrics.csv',False)
