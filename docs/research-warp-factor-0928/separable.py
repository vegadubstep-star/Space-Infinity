from test import *
# Numerical source-only compact alternative: factor the stationary shape into
# a discontinuous saw and continuous periodic quadratic difference.
# This removes the warp lattice, amount interpolation and its memory.
def primitive(p,inc,kind='Q'):
    # Variable cap per sample, smooth fade near cutoff, exact two-tier interpolation.
    p=np.mod(p,1); inc=np.asarray(inc)+np.zeros_like(p)
    # cap 2048 bank extends test pitches at higher rates; handled analytically here.
    allowed=.48/np.maximum(1.e-14,abs(inc)); j=np.searchsorted(-caps,-allowed,side='left').clip(0,len(caps)-1)
    blend=np.clip((caps[j]/allowed-.875)/.125,0,1)
    blend=np.where(j==len(caps)-1,0,blend)
    y=np.zeros_like(p)
    for tier in np.unique(j):
        idx=j==tier
        for ti,wt in [(tier,1-blend[idx]),(min(tier+1,len(caps)-1),blend[idx])]:
            h=caps[ti]; N=sizes[ti]; k=np.arange(1,h+1); w=2j*np.pi*k
            spec=np.zeros((1,N//2+1),complex)
            spec[:,1:h+1]=N*(-2/w if kind=='saw' else 1/w**2)
            table=irfft(spec,n=N,axis=-1).astype(np.float32)
            y[idx]+=wt*lag6(table,p[idx],np.zeros(np.count_nonzero(idx),dtype=int))
    return y
def separated(mode,x,a,step,ds,relative):
    if mode=='mirror': split=np.full_like(x,.5); A=2*(1+a); B=2*(1-a); dc=a/2
    else: split=.5+.45*a; A=1/split; B=1/(1-split); dc=.5-split
    q=primitive(x,step); shifted=primitive(x-split,step-ds if relative else step)
    return primitive(x,step,'saw')+(A-B)*(q-shifted)+dc
def runsep():
    rate=48000;n=rate;t=np.arange(n)/rate; rows=[]
    for mode in ['mirror','pwm']:
      dense=banks(mode,257)
      for f in [443,881,1759]:
       for m in [1,17,101,701]:
        ref1,win=moving_ref(mode,f,m,rate,32,n);ref2,_=moving_ref(mode,f,m,rate,64,n)
        den=np.mean(ref2**2); conv=db(np.mean((ref2-ref1)**2)/den)
        a=.5+.44*np.sin(2*np.pi*m*t); x=(t*f)%1; ds=(.45 if mode=='pwm' else 0)*.44*2*np.pi*m/rate*np.cos(2*np.pi*m*t)
        yd,*_=read(dense,x,a,f/rate,257,3)
        filt=lambda y:irfft(rfft(y)*win,n=n)
        yd=filt(yd)
        for rel in [False,True]:
            y=filt(separated(mode,x,a,f/rate,ds,rel))
            rows.append((mode,f,m,rel,conv,db(np.mean((y-yd)**2)/np.mean(yd**2)),db(np.mean((y-ref2)**2)/den),db(np.mean((yd-ref2)**2)/den)))
    with open(out/'separable.csv','w') as fp:
        w=csv.writer(fp);w.writerow('mode freq modulation relative_speed ref32_vs64_db candidate_vs_dense_db candidate_vs_reference_db dense_vs_reference_db'.split());w.writerows(rows)
if __name__=='__main__':runsep()
