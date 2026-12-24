from test import *
from scipy.special import sici
import scipy.integrate
# Exact analytic clean continuous-time Blackman-Harris windowed sinc frequency response.
R=24; res=256; fc=.42; pi=np.pi
def sinc_response(f):
    return (sici(2*pi*R*(fc+f))[0]+sici(2*pi*R*(fc-f))[0])/pi
def H(f):
    f=np.asarray(f)
    def a(x):
        return .35875*sinc_response(x)+sum(.5*v*(sinc_response(x+k/(2*R))+sinc_response(x-k/(2*R))) for k,v in enumerate([.48829,.14128,.01168],1))
    return a(f)/a(0)
T=np.arange(R*res+1)/res
h=np.sinc(2*fc*T)*(2*fc)*(.35875+.48829*np.cos(pi*T/R)+.14128*np.cos(2*pi*T/R)+.01168*np.cos(3*pi*T/R))
# reverse integrate tail, normalized total response; positive phase-sided
# step correction = -integral from t to R. The exact repository formula
# is checked for sign below against analytic spectral response.
norm=2*scipy.integrate.trapezoid(h,T)
step=-np.r_[scipy.integrate.cumulative_trapezoid(h[::-1],T)[::-1],0]/norm
# step should be negative at 0; reverse integral of step is positive.
ramp=-np.r_[scipy.integrate.cumulative_trapezoid(step[::-1],T)[::-1],0]
# periodic positive side plus negative side; correction for saw jump -2.
def periodic(p,inc,table,signed=False):
    p=np.mod(p,1); z=np.zeros_like(p); d=np.maximum(np.abs(inc),1.e-30)
    for n in range(int(np.ceil(R*np.max(d)))+1):
        z+=np.interp((p+n)/d,T,table,right=0.)
        z+=(-1 if signed else 1)*np.interp((1-p+n)/d,T,table,right=0.)
    return z
def saw(p,inc):return 2*p-1-2*periodic(p,inc,step,True)
def Q(p,inc):
    p=np.mod(p,1); return -.5*(p*p-p+1/6)+abs(inc)*periodic(p,inc,ramp)
def output(mode,x,a,d,ds,relative):
    if mode=='mirror': split=.5; A=2*(1+a); B=2*(1-a); dc=a/2
    else: split=.5+.45*a; A=1/split; B=1/(1-split); dc=.5-split
    return saw(x,d)+(A-B)*(Q(x,d)-Q(x-split,d-ds if relative else d))+dc
def ref(mode,f,m,rate,R,n):
    # Same continuous residual reference as moving_ref, but target exact clean
    # kernel frequency response rather than arbitrary common passband.
    t=(np.arange(n*R,dtype=float)+.5)/(rate*R)
    a=np.full_like(t,.751) if m==0 else .5+.44*np.sin(2*pi*m*t)
    phase=(t*f)%1;y=raw(mode,phase,a)-(2*phase-1)
    sp=rfft(y)/len(y);k=np.arange(n//2+1)
    sp=sp[:len(k)]*np.exp(-1j*pi*k/(rate*R))
    harmonic=np.arange(1,(len(k)-1)//f+1);sp[harmonic*f]+=-2/(2j*pi*harmonic)
    win=H(k/rate)
    return irfft(sp*win*n,n=n)
def main():
    print('step zero',step[0],'ramp zero',ramp[0],'H0',H(0),'H.42',H(.42),'H.5',H(.5),flush=True)
    rows=[]
    for rate in [44100,48000,96000]:
      n=rate;t=np.arange(n)/rate
      for mode in ['mirror','pwm']:
       for f in [443,881,1759]:
        for m in [0,1,17,101,701]:
            r1=ref(mode,f,m,rate,32,n);r2=ref(mode,f,m,rate,64,n)
            den=np.mean(r2**2); conv=db(np.mean((r2-r1)**2)/den)
            a=np.full(n,.751) if m==0 else .5+.44*np.sin(2*pi*m*t);x=(t*f)%1
            ds=(.45 if mode=='pwm' else 0)*.44*2*pi*m/rate*np.cos(2*pi*m*t)
            for relative in [False,True]:
                y=output(mode,x,a,f/rate,ds,relative)
                v=db(np.mean((y-r2)**2)/den)
                rows.append((rate,mode,f,m,relative,conv,v))
                if m==0: print(rate,mode,f,relative,v,flush=True)
    with open(out/'event-factor.csv','w') as fp:
        w=csv.writer(fp);w.writerow('rate mode freq modulation relative_speed reference32vs64_db error_db'.split());w.writerows(rows)
if __name__=='__main__':main()
