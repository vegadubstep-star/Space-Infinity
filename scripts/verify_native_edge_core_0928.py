"""Coherent native oscillator-only Fourier analysis, no host/plugin claim."""
import csv, pathlib, subprocess, sys
import numpy as np

exe = pathlib.Path(sys.argv[1]).resolve()
output = pathlib.Path(sys.argv[2])
output.parent.mkdir(parents=True, exist_ok=True)
subprocess.run([str(exe)], check=True)
records = []
stack_records = []
clean_records = []
clean_stack_records = []
shared_records = []
clean_shared_records = []
positive_records = []
clean_positive_records = []
disjoint_records = []
disjoint_vector_records = []
clean_disjoint_records = []
clean_disjoint_vector_records = []
prepared_records = []
clean_prepared_records = []
adjacent_records = []
clean_adjacent_records = []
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
                raw_stack = subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset),"stack"])
                v=np.frombuffer(raw_stack,dtype="<f4").reshape(-1,3)
                assert len(v)==sr and np.isfinite(v).all()
                assert np.max(abs(v[:,2]-x[:,2]))<=1.e-6,(sr,f,shape,offset,"stack parity")
                yv=np.abs(np.fft.rfft(v,axis=0))**2
                av=10*np.log10(np.maximum(1.e-30,yv[z].sum(0))/yv[1:].sum(0))
                fd=10*np.log10(yv[f,2]/yv[f,0])
                assert av[2]<=-80 and av[2]<=av[1]-25 and abs(fd)<=.1,(sr,f,shape,offset,av,fd)
                stack_records.append((sr,f,shape,offset,*av,fd))
                shared=np.frombuffer(subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset),"shared"]),dtype="<f4").reshape(-1,3)
                assert np.max(abs(shared[:,2]-x[:,2]))<=1.e-6,(sr,f,shape,offset,"shared parity")
                ys=np.abs(np.fft.rfft(shared,axis=0))**2
                ash=10*np.log10(np.maximum(1.e-30,ys[z].sum(0))/ys[1:].sum(0))
                fs=10*np.log10(ys[f,2]/ys[f,0])
                assert ash[2]<=-80 and ash[2]<=ash[1]-25 and abs(fs)<=.1,(sr,f,shape,offset,ash,fs)
                shared_records.append((sr,f,shape,offset,*ash,fs))
                positive=np.frombuffer(subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset),"positive"]),dtype="<f4").reshape(-1,3)
                assert np.max(abs(positive[:,2]-x[:,2]))<=1.e-6,(sr,f,shape,offset,"positive parity")
                yp=np.abs(np.fft.rfft(positive,axis=0))**2
                ap=10*np.log10(np.maximum(1.e-30,yp[z].sum(0))/yp[1:].sum(0))
                fp=10*np.log10(yp[f,2]/yp[f,0])
                assert ap[2]<=-80 and ap[2]<=ap[1]-25 and abs(fp)<=.1,(sr,f,shape,offset,ap,fp)
                positive_records.append((sr,f,shape,offset,*ap,fp))
                for mode,target in (("disjoint",disjoint_records),("disjoint-vector",disjoint_vector_records),("prepared",prepared_records),("adjacent",adjacent_records)):
                    q=np.frombuffer(subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset),mode]),dtype="<f4").reshape(-1,3)
                    assert len(q)==sr and np.isfinite(q).all()
                    assert np.max(abs(q[:,2]-x[:,2]))<=1.e-6,(sr,f,shape,offset,mode,"parity")
                    power=np.abs(np.fft.rfft(q,axis=0))**2
                    aq=10*np.log10(np.maximum(1.e-30,power[z].sum(0))/power[1:].sum(0))
                    fq=10*np.log10(power[f,2]/power[f,0])
                    assert aq[2]<=-80 and aq[2]<=aq[1]-25 and abs(fq)<=.1,(sr,f,shape,offset,mode,aq,fq)
                    target.append((sr,f,shape,offset,*aq,fq))
                for mode, target in (("scalar",clean_records),("stack",clean_stack_records),("shared",clean_shared_records),("positive",clean_positive_records),("disjoint",clean_disjoint_records),("disjoint-vector",clean_disjoint_vector_records),("prepared",clean_prepared_records),("adjacent",clean_adjacent_records)):
                    raw_clean=subprocess.check_output([str(exe),str(sr),str(f),str(shape),str(offset),mode,"clean"])
                    xc=np.frombuffer(raw_clean,dtype="<f4").reshape(-1,3)
                    assert len(xc)==sr and np.isfinite(xc).all()
                    yc=np.abs(np.fft.rfft(xc,axis=0))**2
                    ac=10*np.log10(np.maximum(1.e-30,yc[z].sum(0))/yc[1:].sum(0))
                    fc=10*np.log10(yc[f,2]/yc[f,0])
                    assert ac[2]<=-80 and ac[2]<=ac[1]-25 and abs(fc)<=.1,(sr,f,shape,offset,ac,fc)
                    # Improved clean rejection; raw remains unmodified, the
                    # original kernel's performance and spectral gates intact.
                    assert ac[2]<alias[2]+10*np.log10(.65),(sr,f,shape,offset,alias,ac)
                    if mode=="scalar":clean_scalar=xc[:,2].copy()
                    else:assert np.max(abs(xc[:,2]-clean_scalar))<=1.e-6,(sr,f,shape,offset,"clean stack parity")
                    target.append((sr,f,shape,offset,*ac,fc))
with output.open('w',newline='') as file:
    writer=csv.writer(file)
    writer.writerow(("rate","frequency","shape","phase","raw_nh_dbc","polyblep_nh_dbc","new_nh_dbc","fundamental_delta_db"))
    writer.writerows(records)
print(f"PASS {len(records)} oscillator-only cases; worst candidate nonharmonic {max(x[6] for x in records):.2f} dBc, minimum improvement {min(x[5]-x[6] for x in records):.2f} dB")

with output.with_name(output.stem+"-stack.csv").open('w',newline='') as file:
    writer=csv.writer(file)
    writer.writerow(("rate","frequency","shape","phase","raw_nh_dbc","polyblep_nh_dbc","new_nh_dbc","fundamental_delta_db"))
    writer.writerows(stack_records)
print(f"PASS {len(stack_records)} dispatched stack Fourier cases; worst candidate nonharmonic {max(x[6] for x in stack_records):.2f} dBc")

for suffix,rows in (("-clean",clean_records),("-clean-stack",clean_stack_records),("-shared",shared_records),("-clean-shared",clean_shared_records),("-positive",positive_records),("-clean-positive",clean_positive_records),("-disjoint",disjoint_records),("-disjoint-vector",disjoint_vector_records),("-clean-disjoint",clean_disjoint_records),("-clean-disjoint-vector",clean_disjoint_vector_records),("-prepared",prepared_records),("-clean-prepared",clean_prepared_records),("-adjacent",adjacent_records),("-clean-adjacent",clean_adjacent_records)):
    with output.with_name(output.stem+suffix+".csv").open('w',newline='') as file:
        writer=csv.writer(file)
        writer.writerow(("rate","frequency","shape","phase","raw_nh_dbc","polyblep_nh_dbc","new_nh_dbc","fundamental_delta_db"))
        writer.writerows(rows)
    print(f"PASS {len(rows)} {suffix} cases; worst candidate nonharmonic {max(x[6] for x in rows):.2f} dBc")
