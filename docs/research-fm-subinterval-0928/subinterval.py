"""Sine PM event-time reconstruction only, no audio engine oversampling.
Analytic intermediate modulator and rate known in this mathematical model.
"""
import csv, numpy as np
from fm_event_model import (root, qfunc,qder,true_roots,reference,exact_events,
    sample_events,apply_events,nonharm,db,phi)
rows=[]
for rate in (48000,96000):
 for f in (443,881,1759):
  for m in (2,4):
   for a in (.15,.6,1.2):
    ev,dc=true_roots(m,a);ref,Hm=reference(rate,f,m,a,ev,dc)
    t=np.arange(rate)/rate;q=qfunc(f*t,m,a)
    raw=2*(q%1)-1
    sine=2*a*(Hm-1)*np.sin(2*np.pi*m*f*t+phi)
    truth,sig=exact_events(rate,f,ev);energy=np.mean(ref*ref)
    oracle=apply_events(raw,truth,sig)+sine
    for factor in (1,2,4,8):
      qt=np.arange(rate*factor+1)/(rate*factor)
      qsub=qfunc(f*qt,m,a);dsub=qder(f*qt,m,a)*f/(rate*factor)
      times,signs,di,nz,mx=sample_events(qsub,dsub)
      y=apply_events(raw,times/factor,signs)+sine
      result=dict(rate=rate,hz=f,ratio=m,beta=a,subintervals=factor,events_exact=len(truth),events_found=len(times),max_per_subinterval=mx,
         error_db=db(np.mean((y-ref)**2)/energy),oracle_error_db=db(np.mean((oracle-ref)**2)/energy),nonharmonic_dbc=nonharm(y,f))
      rows.append(result)
    print(rate,f,m,a,[(r['subintervals'],round(r['error_db'],2),r['events_found']-r['events_exact']) for r in rows[-4:]],flush=True)
    with (root/'subinterval.csv').open('w',newline='') as fp:
      w=csv.DictWriter(fp,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
