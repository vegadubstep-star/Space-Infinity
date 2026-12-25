"""Numerical source feasibility ONLY; no plugin or DAW. Same amplitude target,
causal minimum-phase impulse and exact finite step/ramp correction."""
import numpy as np,csv
from scipy.signal import minimum_phase
from pathlib import Path
P=Path(__file__).parent
step_table=np.loadtxt(P/'step-table.csv',delimiter=',')[:,0]
grid=np.arange(len(step_table))/256
def original_step(t):
    return (t>=0)+np.where(t>=0,1.,-1.)*np.interp(abs(t),grid,step_table,right=0.)
def kernel(os):
    # Original integrated response, differentiate as uniform box mass.
    edges=np.arange(-24,24+1/os*.5,1/os)
    H=original_step(edges).astype(float)
    h=np.diff(H); h=(h+h[::-1])/2; h/=h.sum()
    # Even number of taps gives exactly centred box impulse; half=False
    # retains amplitude rather than square-root amplitude.
    mm=minimum_phase(h,method='homomorphic',half=False,n_fft=2**21)
    mm/=mm.sum()
    return h,mm
def transfer(h,os,frequencies,origin):
    q=np.asarray(frequencies)
    t=origin+(np.arange(len(h))+.5)/os
    ret=[]
    for f in np.array_split(q,max(1,len(q)//256+1)):
        ret.extend(np.sinc(f/os)*(np.exp(-2j*np.pi*f[:,None]*t)@h))
    return np.array(ret)
def shape(mode,a):
    if mode=='mirror':return .5,2*(1+a),2*(1-a)
    s=.5+.45*a;return s,1/s,1/(1-s)
def raw(p,s,A,B):return np.where(p<s,A*p-1,A*s+B*(p-s)-1)
def dc(s,A,B):return .5*A*s*s-s+(A*s-1)*(1-s)+.5*B*(1-s)**2
def primitive(q,s,A,B):
    i=np.floor(q);p=q-i;u=p-s
    return i*dc(s,A,B)+np.where(p<s,.5*A*p*p-p,.5*A*s*s-s+(A*s-1)*u+.5*B*u*u)
class Causal:
    def __init__(self, h, os):
        self.h=h;self.os=os;self.length=len(h)/os
        self.S=np.r_[0.,np.cumsum(h)];self.R=np.r_[0.,np.cumsum((self.S[:-1]+self.S[1:])/(2*os))]
        self.mu=np.dot(h,(np.arange(len(h))+.5)/os)
    def residual(self,t):
        # S piecewise linear, R piecewise quadratic for box impulse.
        x=t*self.os;i=np.minimum(x.astype(int),len(self.h)-1);frac=x-i
        S=self.S[i]+self.h[i]*frac
        R=self.R[i]+(self.S[i]*frac+.5*self.h[i]*frac*frac)/self.os
        return np.where(t<self.length,S-1,0.),np.where(t<self.length,R-t+self.mu,0.)
    def render(self,p,rate,s,A,B):
        slope=np.where(p<s,A,B)*rate
        y=raw(p,s,A,B)-self.mu*slope
        for location,J,D in ((0.,-2.,(A-B)*rate),(s,0.,(B-A)*rate)):
            t=((p-location)%1)/rate
            for k in range(int(np.ceil(self.length*rate))+1):
                e,r=self.residual(t+k/rate);y+=J*e+D*r
        return y
def direct_box(h,os,p,rate,s,A,B):
    # Independently integrate across each box interval, including every
    # wrap/split via periodic antiderivative. No event correction code.
    edges=np.arange(len(h)+1)/os
    result=[]
    for q in np.array_split(p,max(1,len(p)//128)):
        F=primitive(q[:,None]-rate*edges[None,:],s,A,B)
        result.extend((-(np.diff(F,axis=1))*os/rate)@h)
    return np.asarray(result)
def db(x):return 20*np.log10(max(float(x),1e-30))
def waveform_metrics(y):
    return float(np.sqrt(np.mean(y*y))),float(np.max(abs(y))),float(np.max(abs(np.diff(y))))
def coeff(k,s,A,B):
    w=2j*np.pi*k
    return (-2+(A-B)*(1-np.exp(-w*s))/w)/w
def main():
    rows=[];filter_rows=[];refrows=[]
    for os in (64,128):
        h,m=kernel(os);c=Causal(m,os);linear=Causal(h,os)
        freq=np.linspace(.0001,.46,461)
        H=transfer(h,os,freq,-24);M=transfer(m,os,freq,0)
        band=freq<=20/48
        phase=np.unwrap(np.angle(M));delay=-np.gradient(phase,freq)/(2*np.pi)
        error=20*np.log10(np.maximum(abs(M),1e-30)/np.maximum(abs(H),1e-30))
        print('os',os,'moment',c.mu,'max_mag_diff_0_20k48_dB',np.max(abs(error[band])),'group_delay_range',delay[band].min(),delay[band].max(),flush=True)
        for f,a,b,g,e in zip(freq,H,M,delay,error):filter_rows.append(dict(os=os,frequency_cycles=f,original_db=db(abs(a)),causal_db=db(abs(b)),delta_db=e,causal_group_delay_samples=g))
        # Independent exact-box convolution equivalence, including
        # overlapping events at high rate and extreme warp.
        for mode in ('mirror','pwm'):
            for rate in (.00919,.0366,.092,.28):
                s,A,B=shape(mode,.94);p=(np.arange(511)*rate+.137)%1
                y=c.render(p,rate,s,A,B);ref=direct_box(m,os,p,rate,s,A,B)
                err=np.max(abs(y-ref))
                refrows.append(dict(os=os,mode=mode,rate=rate,max_error=err,relative_rms_db=db(np.linalg.norm(y-ref)/np.linalg.norm(ref))))
                assert err<4e-8,(os,mode,rate,err)
        for host in (48000,96000):
            for hz in (443,881,1759):
                for mode in ('mirror','pwm'):
                    for amount in (.25,.75,.98):
                        rate=hz/host;s,A,B=shape(mode,amount);p=(np.arange(host)*rate+.137)%1
                        y=c.render(p,rate,s,A,B);spec=np.fft.rfft(y)/host
                        k=np.arange(1,20000//hz+1);freq=k*rate
                        expected=coeff(k,s,A,B)*np.exp(2j*np.pi*k*.137)
                        M=transfer(m,os,freq,0);H=transfer(h,os,freq,-24)
                        v=spec[k*hz]
                        # A separate continuous filtered harmonic target.
                        diff=db(np.linalg.norm(v-expected*M)/np.linalg.norm(expected*M))
                        magdelta=20*np.log10(np.maximum(abs(M),1e-30)/np.maximum(abs(H),1e-30))
                        harmonic=expected*H
                        # Fit single delay from the fundamental phase only;
                        # quantify residual after removing that delay.
                        d=-np.angle(M[0]/H[0])/(2*np.pi*freq[0])
                        phaseerr=db(np.linalg.norm(expected*M*np.exp(2j*np.pi*freq*d)-harmonic)/np.linalg.norm(harmonic))
                        rms,pk,st=waveform_metrics(y)
                        linear_wave=linear.render((p+24*rate)%1,rate,s,A,B)
                        lrms,lpk,lst=waveform_metrics(linear_wave)
                        common=np.zeros(len(spec),bool);common[20:20001]=True;common[k*hz]=False
                        nh=db(np.linalg.norm(spec[common])/np.linalg.norm(v))
                        rows.append(dict(os=os,host=host,hz=hz,mode=mode,amount=amount,mu_samples=c.mu,maximum_harmonic_mag_difference_db=np.max(abs(magdelta)),relative_harmonic_error_vs_causal_reference_db=diff,relative_phase_aligned_waveform_error_db=phaseerr,nonharmonic_common_band_dbc=nh,rms=rms,peak=pk,max_step=st,linear_rms=lrms,linear_peak=lpk,linear_max_step=lst,rms_delta_db=db(rms/lrms),crest_delta_db=db((pk/rms)/(lpk/lrms)),max_step_ratio=st/lst))
    for name,rr in [('frequency-response.csv',filter_rows),('stationary.csv',rows),('independent-box.csv',refrows)]:
        with (P/name).open('w',newline='') as f:
            w=csv.DictWriter(f,fieldnames=list(rr[0]));w.writeheader();w.writerows(rr)
    for os in (64,128):
        q=[r for r in rows if r['os']==os]
        print('os',os,'cases',len(q),'worst harmonic amplitude delta',max(r['maximum_harmonic_mag_difference_db'] for r in q),
              'worst sampled vs continuous harmonic error',max(r['relative_harmonic_error_vs_causal_reference_db'] for r in q),
              'worst phase-aligned waveform error',max(r['relative_phase_aligned_waveform_error_db'] for r in q),
              'worst nonharmonic common band',max(r['nonharmonic_common_band_dbc'] for r in q),flush=True)
if __name__=='__main__':main()
