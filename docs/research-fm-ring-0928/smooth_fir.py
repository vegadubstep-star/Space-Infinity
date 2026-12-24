"""Discrete shared smooth-term FIR, derived from continuous StepTable response.
No original music; stationary technical sine-PM test only.
"""
import numpy as np, pathlib,csv
from fm_event_model import true_roots,reference,db,nonharm,phi,tail,grid,res,R
base=pathlib.Path(__file__).parent
h=np.diff(tail)*res
# Exact continuous response of the piecewise-linear cumulative table.
def response(z):
 result=[]
 for i in range(0,len(z),128):
  w=2*np.pi*z[i:i+128];safe=np.where(w==0,1.,w)
  value=2*((np.sin(safe[:,None]*grid[1:])-np.sin(safe[:,None]*grid[:-1]))/safe[:,None])@h
  result.extend(np.where(w==0,1.,value))
 return np.array(result)
n=np.arange(R+1)
sample=np.empty(R+1);sample[0]=h[0]
for k in range(1,R+1):sample[k]=.5*(h[k*res-1]+(h[k*res] if k<R else 0.))
sample/=sample[0]+2*sum(sample[1:])
def design(stop):
 z=np.linspace(0,stop,2049);H=response(z);A=np.cos(2*np.pi*z[:,None]*n);A[:,1:]*=2
 # Solve for zero-phase symmetric 49-tap FIR. Full Nyquist fit is well
 # conditioned; exact unity DC imposed by adjusting the central coefficient.
 c=np.linalg.lstsq(A,H,rcond=1e-12)[0];c[0]+=1-(c[0]+2*sum(c[1:]));return c
fit=design(.5)
freq=np.linspace(0,.5,2049);H=response(freq)
for name,c in [('sample',sample),('fit',fit)]:
 A=np.cos(2*np.pi*freq[:,None]*n);A[:,1:]*=2
 error=A@c-H
 print(name,'max response error all/0-.2',max(abs(error)),max(abs(error[freq<=.2])), 'DC',c[0]+2*sum(c[1:]),'l1',abs(c[0])+2*sum(abs(c[1:])))
np.savetxt(base/'smooth_fir_coefficients.csv',np.column_stack((n,sample,fit)),delimiter=',',header='offset,sampled,fit',comments='')
rows=[]
for rate in (48000,96000):
 for hz in (443,881,1759):
  for ratio in (2,4):
   for beta in (.15,.6,1.2):
    ev,dc=true_roots(ratio,beta);ref,Hm=reference(rate,hz,ratio,beta,ev,dc)
    omega=2*np.pi*ratio*hz/rate
    signal=2*beta*np.sin(omega*np.arange(rate)+phi)
    for factor in (1,2,4,8):
     raw=np.fromfile(base/'raw'/f'{rate}-{hz}-{ratio}-{round(beta*100)}-{factor}.bin',np.float32).astype(float)
     assert len(raw)==rate
     oracle=raw+(Hm-1)*signal
     for method,c in [('sample',sample),('fit',fit)]:
      # Implement direct finite convolution rather than restoring a
      # frequency response known only to the stationary reference.
      v=c[0]*signal
      for k in range(1,R+1):v+=c[k]*(np.roll(signal,k)+np.roll(signal,-k))
      y=raw+v-signal
      rows.append(dict(rate=rate,hz=hz,ratio=ratio,beta=beta,factor=factor,method=method,relative_error_db=db(np.mean((y-ref)**2)/np.mean(ref*ref)),oracle_relative_db=db(np.mean((oracle-ref)**2)/np.mean(ref*ref)),relative_vs_oracle_db=db(np.mean((y-oracle)**2)/np.mean(oracle*oracle)),nonharmonic_dbc=nonharm(y,hz)))
with (base/'smooth_fir.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
for method in ('sample','fit'):
 g=[r for r in rows if r['method']==method]
 print(method,'max oracle deviation',max(r['relative_vs_oracle_db'] for r in g),'worst factor8',max(r['relative_error_db'] for r in g if r['factor']==8))
