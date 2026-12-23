"""Coherent native oscillator-only Fourier analysis, no host/plugin claim."""
import csv, pathlib, subprocess, sys
import numpy as np

exe = pathlib.Path(sys.argv[1]).resolve()
output = pathlib.Path(sys.argv[2])
output.parent.mkdir(parents=True, exist_ok=True)
subprocess.run([str(exe)], check=True)
records = []
for sr in (44100,48000,96000):
    for f in (110,220,440,880,1760,3520,7040):
        for shape in (0,1):
            for offset in (.137,.731):
                raw = subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset)])
                x = np.frombuffer(raw,dtype="<f4").reshape(-1,3)
                assert len(x)==sr and np.isfinite(x).all()
                y=np.abs(np.fft.rfft(x,axis=0))**2
                z=np.ones(len(y),bool);z[0]=False;z[f::f]=False
                alias=10*np.log10(np.maximum(1.e-30,y[z].sum(0))/y[1:].sum(0))
                fundamental=10*np.log10(y[f,2]/y[f,0])
                assert alias[2] <= -80, (sr,f,shape,offset,alias)
                assert alias[2] <= alias[1]-25, (sr,f,shape,offset,alias)
                assert abs(fundamental) <= .1,(sr,f,shape,offset,fundamental)
                records.append((sr,f,shape,offset,*alias,fundamental))
with output.open('w',newline='') as file:
    writer=csv.writer(file)
    writer.writerow(("rate","frequency","shape","phase","raw_nh_dbc","polyblep_nh_dbc","new_nh_dbc","fundamental_delta_db"))
    writer.writerows(records)
print(f"PASS {len(records)} oscillator-only cases; worst candidate nonharmonic {max(x[6] for x in records):.2f} dBc, minimum improvement {min(x[5]-x[6] for x in records):.2f} dB")
