"""Source-only diagnostic: exact sinusoidal phase modulation event crossings.
Compare all signed wrap events from linear or cubic local phase observations.
Original clean StepTable from prior actual source core. No music/audio export.
"""
import csv, math
from pathlib import Path
import numpy as np
from scipy.optimize import brentq
root=Path(__file__).parent
table=np.loadtxt(root/'table.csv',delimiter=',')[:,0]
grid=np.arange(len(table))/256
def E(d):return np.where(d>=0,1.,-1.)*np.interp(np.abs(d),grid,table,right=0.)
def exact_events(carrier,mod,depth,end,p0=.137,th=.231):
    # Phase in cycles at continuous time (seconds).
    w=2*math.pi*mod
    phase=lambda t: carrier*t+depth*math.sin(w*t+th)+p0
    points=[0.,end]
    # Split at every genuine stationary point of phase, including backwards motion.
    if depth*w>carrier:
        a=math.acos(-carrier/(depth*w))
        for x in (a,-a):
            for k in range(-2,math.ceil(end*mod)+3):
                t=(x+2*math.pi*k-th)/w
                if 0<t<end:points.append(t)
    points.sort();events=[]
    for a,b in zip(points,points[1:]):
        pa,pb=phase(a),phase(b)
        dg=1 if pb>pa else -1
        for target in range(math.floor(min(pa,pb))+1,math.floor(max(pa,pb))+1):
            ts=brentq(lambda t:phase(t)-target,a,b,xtol=1e-15)
            events.append((ts,dg))
    return sorted(events)
def local_events(p,method):
    # Use centred endpoint derivatives: one future sample beyond each interval.
    # Cubic root isolation splits at every derivative root; no monotonicity shortcut.
    if method in ('quintic','septic'):
        degree=5 if method=='quintic' else 7
        radius=degree//2
        offsets=np.arange(-radius,radius+2)
        inv=np.linalg.inv(np.vander(offsets,N=degree+1,increasing=True))
        # Subtract the large unwrapped centre before polynomial fitting.
        iseq=np.arange(radius,len(p)-radius-1)
        y=p[iseq[:,None]+offsets[None,:]]-p[iseq,None]
        cs=y@inv.T
        der=cs[:,1:]*np.arange(1,degree+1)
        # Bernstein coefficients of derivative on [0,1] establish monotonicity
        # without root search in most intervals. Otherwise solve all derivative roots.
        m=degree-1
        conv=np.zeros((m+1,m+1))
        for k in range(m+1):
            for j in range(k+1):conv[k,j]=math.comb(k,j)/math.comb(m,j)
        bern=der@conv.T
        mono=(np.min(bern,axis=1)>0)|(np.max(bern,axis=1)<0)
        events=[]
        for row,i in enumerate(iseq):
            c=cs[row];base=p[i]
            points=[0.,1.]
            if not mono[row]:
                rr=np.polynomial.polynomial.polyroots(der[row])
                points.extend(r.real for r in rr if abs(r.imag)<1e-8 and 0<r.real<1)
                points.sort()
            val=lambda t:float(np.polynomial.polynomial.polyval(t,c))
            for a,b in zip(points,points[1:]):
                pa,pb=val(a)+base,val(b)+base
                sg=1 if pb>pa else -1
                for target in range(math.floor(min(pa,pb))+1,math.floor(max(pa,pb))+1):
                    dt=brentq(lambda t:val(t)-(target-base),a,b,xtol=1e-12)
                    events.append((i+dt,sg))
        return sorted(events)
    events=[]
    for i in range(1,len(p)-2):
        lo,hi=p[i:i+2];d=hi-lo
        if method=='linear':coeff=(0.,0.,d,lo);points=[0.,1.]
        else:
            m0=.5*(p[i+1]-p[i-1]);m1=.5*(p[i+2]-p[i])
            a=m0+m1-2*d;b=3*d-2*m0-m1;c=m0;coeff=(a,b,c,lo);points=[0.,1.]
            if abs(a)>1e-16:
                disc=4*b*b-12*a*c
                if disc>0:
                    z=math.sqrt(disc)
                    for q in ((-2*b-z)/(6*a),(-2*b+z)/(6*a)):
                        if 0<q<1:points.append(q)
            elif abs(b)>1e-16:
                q=-c/(2*b)
                if 0<q<1:points.append(q)
            points.sort()
        a,b,c,d=coeff
        val=lambda t:((a*t+b)*t+c)*t+d
        for l,r in zip(points,points[1:]):
            pl,pr=val(l),val(r);direction=1 if pr>pl else -1
            for target in range(math.floor(min(pl,pr))+1,math.floor(max(pl,pr))+1):
                t=brentq(lambda t:val(t)-target,l,r,xtol=1e-12)
                events.append((i+t,direction))
    return sorted(events)
def corrected(raw,events):
    y=raw.copy()
    for t,sgn in events:
        k=np.arange(max(0,math.floor(t)-25),min(len(raw),math.floor(t)+27))
        y[k]+=-2*sgn*E(k-t)
    return y
def rel(a,b):return 10*math.log10(max(np.mean((a-b)**2)/np.mean(b*b),1e-30))
rows=[]
for fs in (48000,96000):
    cases=[(carrier,mod,depth,.137,.231,"normal") for carrier,mod in ((220,110),(880,110),(880,880),(1760,880),(880,3520),(3520,3520)) for depth in (.15,.75,1.5)]
    cases += [(880,mod,1.5,.137,.231,"high") for mod in (6000,12000,18000)]
    # Deliberately move a turning point close to an integer boundary.
    for mod in (880,3520,12000):
        carrier=880;depth=1.5;th=.231;w=2*math.pi*mod
        a=math.acos(-carrier/(depth*w));t0=(a-th)/w
        q=carrier*t0+depth*math.sin(a)
        for eps in (-1e-6,1e-6):
            p0=math.ceil(q)-q+eps
            cases.append((carrier,mod,depth,p0,th,"grazing"))
    for carrier,mod,depth,p0,th,kind in cases:
        if True:
            n=fs//8; t=np.arange(n)/fs
            p=carrier*t+depth*np.sin(2*np.pi*mod*t+th)+p0
            raw=2*(p%1)-1
            exact=[(t*fs,d) for t,d in exact_events(carrier,mod,depth,(n-1)/fs,p0,th)]
            oracle=corrected(raw,exact)[30:-30]
            for name in ('linear','cubic','quintic','septic'):
                e=local_events(p,name);z=corrected(raw,e)[30:-30]
                focus=lambda events:[(t,d) for t,d in events if 30<t<n-30]
                x0,x1=focus(exact),focus(e)
                rows.append(dict(rate=fs,carrier=carrier,mod=mod,phase_depth=depth,kind=kind,phase_offset=p0,method=name,relative_db=rel(z,oracle),
                  raw_relative_db=rel(raw[30:-30],oracle),exact_crossings=len(x0),observed_crossings=len(x1),
                  exact_backwards=sum(d<0 for t,d in x0),observed_backwards=sum(d<0 for t,d in x1)))
with (root/'phase-events.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
