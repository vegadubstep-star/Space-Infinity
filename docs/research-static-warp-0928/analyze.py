import csv,math
import numpy as np
from pathlib import Path
from scipy.signal import fftconvolve
cases=list(csv.DictReader(open("static-warp-cases.csv")))
data=np.memmap("static-warp-float.bin",mode="r",dtype=np.float32)
# Match the actual C++ clean step impulse construction, including truncated
# convolution with 1/4 host-sample triangular shaping.
u=np.arange(-24*256,24*256+1)/256
w=.35875+.48829*np.cos(np.pi*u/24)+.14128*np.cos(2*np.pi*u/24)+.01168*np.cos(3*np.pi*u/24)
h=.84*np.sinc(.84*u)*w
k=np.arange(-63,64);h=fftconvolve(h,(64-np.abs(k))/64**2,mode='same')
h=h/h.sum()
offset=0;rows=[]
for c in cases:
 sr=int(c['rate']);f=int(c['freq']);mode=int(c['mode']);a=float(c['amount'])
 sp=.5 if mode==2 else .5+.45*a
 pi=.5*(1+a) if mode==2 else .5
 m1=2*pi/sp;m2=2*(1-pi)/(1-sp)
 x=np.array(data[offset:offset+2*sr]).reshape((2,sr));offset+=2*sr
 spec=np.fft.rfft(x,axis=1)/sr;power=np.abs(spec)**2
 ks=np.arange(1,sr//(2*f)+1);bins=ks*f
 angular=2j*np.pi*ks
 ideal=(-2+(m2-m1)*(np.exp(-angular*sp)-1)/angular)/angular
 resp=np.cos(2*np.pi*(bins/sr)[:,None]*u[None,:])@h
 expected=ideal*resp
 mask=np.ones(spec.shape[-1],bool);mask[0]=False;mask[bins]=False
 nonharm=10*np.log10(np.sum(power[:,mask],axis=1)/np.sum(power[:,1:],axis=1))
 keep=(bins<=sr*.35)&(np.abs(ideal)>1e-5)
 err=20*np.log10(np.abs(spec[:,bins][:,keep])/np.abs(expected[keep]))
 phase=np.angle(spec[:,bins][:,keep]/expected[keep])
 idealerr=20*np.log10(np.abs(spec[:,bins][:,keep])/np.abs(ideal[keep]))
 rows.append([sr,f,mode,a,*nonharm,nonharm[0]-nonharm[1],*np.max(np.abs(err),axis=1),*np.max(np.abs(phase),axis=1),*np.max(np.abs(idealerr),axis=1),20*np.log10(max(abs(spec[1,bins[0]]/ideal[0]),1e-30)),float(spec[1,0].real-spec[0,0].real)])
with open("static-warp-metrics.csv","w",newline="") as f:
 w=csv.writer(f);w.writerow(["rate","freq","mode","amount","naive_nonharmonic_dbc","corrected_nonharmonic_dbc","gain_db","naive_max_inband_harmonic_error_to_shaped_db","corrected_max_inband_harmonic_error_to_shaped_db","naive_max_inband_phase_error_rad","corrected_max_inband_phase_error_rad","naive_max_inband_harmonic_error_to_ideal_db","corrected_max_inband_harmonic_error_to_ideal_db","corrected_fundamental_db_vs_unshaped","dc_difference"]);w.writerows(rows)
print(len(rows))
