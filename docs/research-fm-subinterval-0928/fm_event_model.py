"""Standalone mathematical sine-PM event reference. Not a plugin or audio deliverable."""
import numpy as np
from pathlib import Path
import csv, functools, math
from scipy.optimize import brentq
root=Path(__file__).parent
tail=np.loadtxt(root/'step-table.txt');R=24;res=256
assert len(tail)==R*res+1 and tail[0]==-.5 and tail[-1]==0
grid=np.arange(len(tail))/res
phi=.137
def db(v):return 10*np.log10(max(float(v),1.e-30))
def qfunc(u,m,a):return u+a*np.sin(2*np.pi*m*u+phi)
def qder(u,m,a):return 1+a*2*np.pi*m*np.cos(2*np.pi*m*u+phi)
def true_roots(m,a):
    points=[0.,1.]
    if a*2*np.pi*m>1:
        x=np.arccos(-1/(a*2*np.pi*m))
        for n in range(-1,m+2):
            for p in (x,-x):
                t=(p+2*np.pi*n-phi)/(2*np.pi*m)
                if 0<t<1:points.append(t)
    points=sorted(points);events=[]
    for l,r in zip(points,points[1:]):
        q0,q1=qfunc(l,m,a),qfunc(r,m,a)
        sig=1 if q1>q0 else -1
        for k in range(math.ceil(min(q0,q1)),math.floor(max(q0,q1))+1):
            if min(q0,q1)<k<max(q0,q1):
                t=brentq(lambda u:qfunc(u,m,a)-k,l,r,xtol=2e-15)
                events.append((t,sig))
    events.sort()
    assert sum(sig for _,sig in events)==1,(m,a,events)
    p=np.array([0.,*[x for x,_ in events],1.])
    dc=-2*np.dot(np.diff(p),np.floor(qfunc((p[:-1]+p[1:])*.5,m,a)))
    return np.array(events),dc
@functools.lru_cache(None)
def response(rate,f):
    # Exact frequency response of the piecewise-linear float step table's
    # implied even impulse (piecewise constant derivative).
    k=np.arange(1,math.ceil(8*rate/f)+1)
    z=k*f/rate;w=2*np.pi*z
    h=np.diff(tail)*res
    # Integrating cosine over each positive half interval; H(0)==1.
    result=[]
    for j in range(0,len(z),128):
        x=w[j:j+128,None]
        result.extend(2*((np.sin(x*grid[1:])-np.sin(x*grid[:-1]))/x)@h)
    return k,np.asarray(result)
def reference(rate,f,m,a,events,dc):
    k,H=response(rate,f)
    derivative=-2*(np.exp(-2j*np.pi*k[:,None]*events[:,0])@events[:,1])
    derivative[k==m]+=a*2*np.pi*m*np.exp(1j*phi)
    c=derivative/(2j*np.pi*k)*H
    spec=np.zeros(rate,complex);spec[0]=dc
    np.add.at(spec,(k*f)%rate,c);np.add.at(spec,(-k*f)%rate,np.conj(c))
    return np.fft.ifft(spec).real*rate,H[k==m][0]
def exact_events(rate,f,events):
    time=(np.arange(f)[:,None]+events[:,0])*rate/f
    sig=np.broadcast_to(events[:,1],time.shape)
    return time.ravel(),sig.ravel()
def sample_events(q,d=None):
    # Reconstruct phase between known endpoints. Cubic Hermite derivative
    # extrema are explicitly split; endpoint-only net crossing is not enough.
    n=len(q)-1
    q0=q[:-1];q1=q[1:];delta=q1-q0
    if d is None:
        a=np.zeros(n);b=np.zeros(n);c=delta;nonmono=np.zeros(n,bool)
    else:
        a=-2*delta+d[:-1]+d[1:];b=3*delta-2*d[:-1]-d[1:];c=d[:-1]
        mid=3*delta-d[:-1]-d[1:]
        nonmono=~(((d[:-1]>=0)&(mid>=0)&(d[1:]>=0))|((d[:-1]<=0)&(mid<=0)&(d[1:]<=0)))
    indices=np.flatnonzero((np.floor(q0)!=np.floor(q1))|nonmono)
    events=[];double_intervals=0;netzero=0;maxper=0
    for i in indices:
        A,B,C,Q=a[i],b[i],c[i],q[i]
        extrema=[]
        if nonmono[i]:
            if abs(A)>1e-20:
                disc=4*B*B-12*A*C
                if disc>0:
                    x=math.sqrt(disc);extrema=[(-2*B+x)/(6*A),(-2*B-x)/(6*A)]
            elif abs(B)>1e-20:extrema=[-C/(2*B)]
        pts=[0.,*sorted(x for x in extrema if 0<x<1),1.]
        count=0
        def eval(t):return ((A*t+B)*t+C)*t+Q
        for l,r in zip(pts,pts[1:]):
            lo,hi=eval(l),eval(r);sgn=1 if hi>lo else -1
            for integer in range(math.ceil(min(lo,hi)),math.floor(max(lo,hi))+1):
                if min(lo,hi)<integer<max(lo,hi):
                    # Actual root at sub-sample time. Bounded bisection.
                    left,right=l,r
                    for _ in range(25):
                        t=(left+right)*.5
                        if (eval(t)<integer)==(sgn>0):left=t
                        else:right=t
                    events.append((i+(left+right)*.5,sgn));count+=1
        maxper=max(maxper,count);double_intervals+=count>1
        netzero+=(count>0 and math.floor(q0[i])==math.floor(q1[i]))
    events=np.array(events)
    return events[:,0],events[:,1],double_intervals,netzero,maxper
def apply_events(raw,time,sig):
    # Equivalent to an event-deposition ring after a fixed R+3 sample delay:
    # one correction for every event and sample within symmetric support.
    # Offline circular scatter only. No audio composition or real-time claim.
    n=len(raw);out=raw.copy()
    for j in range(0,len(time),4096):
        ev=time[j:j+4096,None]
        pos=np.floor(ev).astype(np.int64)+np.arange(-R+1,R+1)[None,:]
        dist=pos-ev
        corr=-2*sig[j:j+4096,None]*np.sign(dist)*np.interp(abs(dist),grid,tail,right=0.)
        np.add.at(out,pos.ravel()%n,corr.ravel())
    return out
def nonharm(y,f):
    p=abs(np.fft.rfft(y))**2
    harm=np.arange(f,len(p),f);fund=p[f]
    mask=np.ones(len(p),bool);mask[0]=False;mask[harm]=False
    return db(p[mask].sum()/max(fund,1e-30))
def run():
    rows=[]
    for rate in (48000,96000):
      n=rate;t=np.arange(n+1)/n
      for f in (443,881,1759):
       for m in (2,4):
        for a in (.15,.6,1.2):
            ev,dc=true_roots(m,a);ref,Hm=reference(rate,f,m,a,ev,dc)
            q=qfunc(f*t,m,a);raw=2*(q[:-1]%1)-1
            sine=2*a*(Hm-1)*np.sin(2*np.pi*m*f*t[:-1]+phi)
            e,sign=exact_events(rate,f,ev)
            energy=np.mean(ref*ref)
            p=np.arange(-2,n+3,dtype=float)/n
            extended=qfunc(f*p,m,a)
            exacty=apply_events(raw,e,sign)+sine
            variants=[("linear",None),("hermite-exact",qder(f*t,m,a)*f/rate),
                ("hermite-2point",(extended[3:-1]-extended[1:-3])*.5),
                ("hermite-4point",(-extended[4:]+8*extended[3:-1]-8*extended[1:-3]+extended[:-4])/12)]
            record=dict(rate=rate,hz=f,ratio=m,beta=a,events_exact=len(e),
                raw_error_db=db(np.mean((raw-ref)**2)/energy),raw_nonharmonic_dbc=nonharm(raw,f),
                exact_event_error_db=db(np.mean((exacty-ref)**2)/energy),exact_event_nonharmonic_dbc=nonharm(exacty,f),
                smooth_term_only_db=db(np.mean(sine*sine)/energy))
            for name,d in variants:
                if d is not None:assert len(d)==n+1
                times,s,di,nz,mx=sample_events(q,d)
                y=apply_events(raw,times,s)+sine
                rows.append(dict(**record,model=name,events_found=len(times),signed_events=int(s.sum()),multi_event_intervals=di,no_net_crossing_intervals=nz,
                    max_events_interval=mx,error_db=db(np.mean((y-ref)**2)/energy),nonharmonic_dbc=nonharm(y,f)))
            print(rate,f,m,a,len(e),record["exact_event_error_db"],[(r["model"],round(r["error_db"],2),r["events_found"]-len(e)) for r in rows[-4:]],flush=True)
            with (root/'fm-events.csv').open('w',newline='') as fp:
                w=csv.DictWriter(fp,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
if __name__=="__main__":run()
