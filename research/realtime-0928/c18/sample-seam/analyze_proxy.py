"""Local reader-output analysis, not a native plugin or subjective listening test."""
import pathlib,sys,csv
import numpy as np
from scipy.signal import resample_poly
root=pathlib.Path(sys.argv[1]);rows=[]
def db(a):return 20*np.log10(max(1.e-15,float(a)))
for r in csv.DictReader((root/'seam-cases.csv').open()):
    case=int(r['case']);rate=int(r['rate']);pitch=int(r['pitch']);kind=int(r['kind'])
    raw=np.fromfile(root/f'case-{case}.raw',dtype=np.float32).reshape(-1,9,2)
    # Common antialias decimation proxy. Actual plugin uses its own filters;
    # do not substitute this for native captures. No gain matching is applied.
    y=resample_poly(raw.astype(np.float64),1,4,axis=0)
    x=y[int(.1*rate):int(.3*rate)]
    base=x[:,0,:]
    refStep=np.max(np.abs(np.diff(base,axis=0)));refAccel=np.max(np.abs(np.diff(base,n=2,axis=0)))
    for m in range(1,9):
        c=x[:,m,:];diff=c-base
        rows.append(dict(**r,mode=m,exact=bool(np.array_equal(raw[:,0,:],raw[:,m,:])),
            rms_delta_db=db(np.sqrt(np.mean(c*c)))-db(np.sqrt(np.mean(base*base))),
            max_step_delta_db=db(np.max(np.abs(np.diff(c,axis=0))))-db(refStep),
            max_accel_delta_db=db(np.max(np.abs(np.diff(c,n=2,axis=0))))-db(refAccel),
            p999_accel_delta_db=db(np.quantile(np.abs(np.diff(c,n=2,axis=0)),.999))-db(np.quantile(np.abs(np.diff(base,n=2,axis=0)),.999)),
            peak_delta_db=db(np.max(np.abs(c)))-db(np.max(np.abs(base))),
            null_rms=float(np.sqrt(np.mean(diff*diff))),
            max_raw_delta=float(np.max(np.abs(raw[:,m,:]-raw[:,0,:])))))
with (root.parent/'proxy-results.csv').open('w') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
for m in range(1,9):
    print('mode',m)
    for k in [1,2]:
        for pitch in [2,4,8]:
            q=[r for r in rows if r['mode']==m and int(r['kind'])==k and int(r['pitch'])==pitch]
            print(k,pitch,*[round(float(np.median([r[field] for r in q])),3) for field in ['max_step_delta_db','max_accel_delta_db','p999_accel_delta_db','rms_delta_db']], 'worst accel',round(max(r['max_accel_delta_db'] for r in q),3))
