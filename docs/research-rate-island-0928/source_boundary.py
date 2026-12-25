"""Optimistic input-rate boundary model: 4x circuit stays 4x; remove input band above 1x or 2x,
then ideal-like finite FIR reconstruction before circuit. No actual low-rate oscillator involved."""
from island import *
def recon(x,q):
    h=firwin(256*q+1,.94/q,window=('kaiser',10.0))
    # Preserve DC gain and exact sample-time alignment (offline noncausal).
    return f32(resample_poly(x,q,1,axis=0,window=h,padtype='constant'))
rows=[]
for host in (48000,96000):
 for f in (443,1759):
  for shape in ('plain','warp','fm'):
   for moving in (False,True):
    src=source(host*4,f,moving,shape)
    reconstructed={q:recon(dec(src,4//q),4//q) for q in (1,2)}
    for cut in (1500,10000):
     for mode in (1,4,5,6):
      refhi,_=filt(src,host,4,moving,cut,mode)
      ref=dec(refhi,4);a=ref[host//8:7*host//8];br=bands(ref,host)
      for fac in (1,2):
       y,_=filt(reconstructed[fac],host,4,moving,cut,mode); y=dec(y,4)
       b=y[host//8:7*host//8];by=bands(y,host)
       row=dict(host=host,pitch=f,source=shape,moving=int(moving),cutoff=cut,mode=mode,source_rate=fac,
        input_commonband_error_db=db(rms(dec(src,4)-dec(reconstructed[fac],4))/max(rms(dec(src,4)),1e-20)),
        relative_error_db=db(rms(a-b)/max(rms(a),1e-20)),rms_change_db=db(rms(b)/max(rms(a),1e-20)),
        mono_change_db=db(rms(b.mean(axis=1))/max(rms(a.mean(axis=1)),1e-20)),
        reference_max_step=float(np.max(np.abs(np.diff(ref,axis=0)))),candidate_max_step=float(np.max(np.abs(np.diff(y,axis=0)))),
        onset_relative_error_db=db(rms(ref[:host//20]-y[:host//20])/max(rms(ref[:host//20]),1e-20)),
        tail_relative_error_db=db(rms(ref[-host//20:]-y[-host//20:])/max(rms(ref[-host//20:]),1e-20)))
       for k,v1,v2 in zip(('80_500','500_2k','2_8k','8_16k','16_24k','24_nyq'),br,by):
        row[k+'_ref_db']=v1;row[k+'_candidate_db']=v2;row[k+'_delta_db']=v2-v1
       rows.append(row)
    print(host,f,shape,moving,'complete',flush=True)
with (p/'source-boundary.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,list(rows[0]));w.writeheader();w.writerows(rows)
print('rows',len(rows))
