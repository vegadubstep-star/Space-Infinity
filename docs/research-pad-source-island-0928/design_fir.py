"""Reproduce the symmetric compensation design; source constants are the
original stored rounded coefficients. Solver/platform last bits may differ."""
import numpy as np
from scipy.signal import remez
fp=np.linspace(0,.15,2000);fs=np.linspace(.35,.5,2000)
k=np.arange(17);f=np.r_[fp,fs]
A=np.cos(2*np.pi*f[:,None]*k);A[:,1:]*=2
C=np.stack([np.r_[1,np.full(16,2)],np.r_[1,2*(-1.)**k[1:]]])
for name,power in [('poly',2),('spline',4)]:
    target=np.r_[2*np.sinc(fp)**2/np.sinc(2*fp)**power,np.zeros_like(fs)]
    mat=np.block([[A.T@A,C.T],[C,np.zeros((2,2))]])
    y=np.linalg.solve(mat,np.r_[A.T@target,[2,0]])[:17]
    print(name,'odd',y[15::-2],'even',y[16::-2])
