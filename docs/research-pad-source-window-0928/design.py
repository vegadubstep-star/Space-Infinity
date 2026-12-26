"""Centered odd reconstruction filter: no future beyond current tile.
Original 4x sample units; equalities DC and symmetric delay.
Least-squares pass band to 0.19 cycles/original sample (host Nyquist .125).
No claim of alias suppression from sampling alone.
"""
import numpy as np
from pathlib import Path
x=np.linspace(0,.19,4096)
out=[]
for n in (8,16,24):
  a=2*np.cos(2*np.pi*x[:,None]*(2*np.arange(n)+1))
  # constrain DC exactly (sum c=.5), regularize near-singular subspace
  z=np.block([[a.T@a+1e-7*np.eye(n),np.ones((n,1))],[np.ones((1,n)),np.zeros((1,1))]])
  c=np.linalg.solve(z,np.r_[a.T@np.ones(len(x)),.5])[:-1]
  out.append('constexpr std::array<float,%d> h%d{%s};'%(n,n,','.join(f'{v:.12g}f' for v in c)))
  print(n,'max pass error',np.max(np.abs(a@c-1)), 'sum',c.sum(), 'l1',2*np.abs(c).sum())
Path(__file__).with_name('coeff.h').write_text('\n'.join(out)+'\n')
