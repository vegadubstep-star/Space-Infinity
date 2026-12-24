"""Standalone mathematical research only: event-local slope weight prediction.
Not actual plugin, arbitrary modulation, perceptual or CPU proof."""
import sys,pathlib,csv
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/'research-warp-factor-0928'))
from event_factor import *
def delta(mode,a):
    if mode=='mirror':return 4*a
    s=.5+.45*a
    return 1/s-1/(1-s)
def event_sum(mode,p,v,a,ad,known_t=None,m=0,rate=48000):
    p=np.mod(p,1)
    v=np.broadcast_to(v,p.shape)
    speed=abs(v)
    inv=np.divide(1.,speed,out=np.zeros_like(speed),where=speed>1e-20)
    res=np.zeros_like(p)
    # A single local-linear phase prediction, with all periodic overlaps.
    # Time of each event relative to current sample, signed by relative velocity.
    for j in range(int(np.ceil(R*np.max(speed)))+1):
        for d in (-p-j,1-p+j):
            dt=d*inv*np.sign(v)
            support=(abs(dt)<R)&(speed>1e-20)
            if known_t is None:
                eventA=np.clip(a+ad*dt,0,1)
            else:
                eventA=.5+.44*np.sin(2*pi*m*(known_t+dt/rate))
            res+=np.where(support,delta(mode,eventA)*speed*np.interp(abs(dt),T,ramp,right=0.),0.)
    return res
def eval_weight(mode,x,a,step,ad,t,m,rate,known=False):
    split=.5 if mode=='mirror' else .5+.45*a
    v=step-(0 if mode=='mirror' else .45*ad)
    # raw retains existing instantaneous shape; only derivative-jump weight
    # evaluated at locally predicted event. For PWM reversed relative crossing
    # uses absolute slope jump (no omitted overlapping corrections).
    rawY=raw(mode,x,a)
    return rawY-2*periodic(x,step,globals()['step'],True) +event_sum(mode,x,step,a,ad,t if known else None,m,rate)-event_sum(mode,x-split,v,a,ad,t if known else None,m,rate)
def run():
 out=pathlib.Path(__file__).with_name('event-weight.csv')
 rows=[]
 for rate in (48000,):
    n=rate;t=np.arange(n)/rate
    for mode in ['mirror','pwm']:
     for f in (443,881,1759):
      for m in (1,17,101,701):
        r32=ref(mode,f,m,rate,32,n);r64=ref(mode,f,m,rate,64,n);den=np.mean(r64**2)
        a=.5+.44*np.sin(2*pi*m*t);ad=.44*2*pi*m/rate*np.cos(2*pi*m*t)
        phase=(t*f)%1;dp=f/rate;ds=.45*ad if mode=='pwm' else np.zeros_like(ad)
        ys=[output(mode,phase,a,dp,ds,False),output(mode,phase,a,dp,ds,True),eval_weight(mode,phase,a,dp,ad,t,m,rate),eval_weight(mode,phase,a,dp,ad,t,m,rate,True)]
        errors=[db(np.mean((y-r64)**2)/den) for y in ys]
        rows.append((rate,mode,f,m,db(np.mean((r32-r64)**2)/den),int(np.sum(dp-ds<=0)),*errors)); print(rows[-1],flush=True)
        with out.open('w') as fp:
            w=csv.writer(fp);w.writerow('rate mode freq modulation ref32vs64_db nonpositive_relative_samples frozen_db local_speed_db local_event_weight_db known_amount_at_predicted_event_db'.split());w.writerows(rows)
if __name__=='__main__':run()
