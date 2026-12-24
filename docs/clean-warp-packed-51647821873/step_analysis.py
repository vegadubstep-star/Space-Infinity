import pathlib, csv,wave,numpy as np
root=pathlib.Path("evidence/full/native-edge-quality/clean-warp-packed")
out=pathlib.Path("next/commit/docs/clean-warp-packed-51647821873")
def wav(p):
 with wave.open(str(p)) as f:
  assert f.getnchannels()==2 and f.getsampwidth()==3
  r=f.getframerate();q=np.frombuffer(f.readframes(f.getnframes()),dtype=np.uint8).reshape(-1,3).astype(np.int32)
 x=q[:,0]|q[:,1]<<8|q[:,2]<<16
 return r,((x^0x800000)-0x800000).reshape(-1,2)/8388608.
rows=[];peaks=[];aligned=[]
for folder in ('C1-48000','C1-96000','reference4x-96000'):
 for sc in (44,46):
  r,x=wav(root/folder/f"render-0-8-{sc}.wav")
  b=r//375; period=b*4
  s=np.max(np.abs(np.diff(x,axis=0)),axis=1);ix=np.arange(1,len(x))
  # distance to nearest parameter edit, applied before each fourth block
  d=np.minimum(ix%period,period-ix%period)
  # note-on/off events multiples of rate/(block*8) blocks; exclude +/- one block from boundary analysis
  notePeriod=b*(r//(b*8))
  nd=np.minimum(ix%notePeriod,notePeriod-ix%notePeriod)
  for label,mask in [('all',d>=0),('exact-boundary',(d==0)&(nd>b)),('within-two-samples',(d<=2)&(nd>b)),('within-eight-samples',(d<=8)&(nd>b)),('interior',(d>8)&(nd>b))]:
   z=s[mask]
   rows.append(dict(folder=folder,rate=r,scenario=sc,group=label,n=len(z),p50=np.median(z),p95=np.percentile(z,95),p99=np.percentile(z,99),p999=np.percentile(z,99.9),max=z.max(),rms=np.sqrt(np.mean(z*z))))
  # Empirical offset only, NOT independently reported by this older run.
  # The new actual native test logs the plugin latency directly.
  inferred=109 if r==48000 else 162 if folder.startswith('reference') else 157
  t=ix-inferred;dist=np.minimum(t%period,period-t%period);note=np.minimum(t%notePeriod,notePeriod-t%notePeriod)
  base=(t>period)&(note>b)&(t<len(x)-period)
  for label,mask in [('inferred_exact',base&(dist==0)),('inferred_within_4',base&(dist<=4)),('inferred_within_24',base&(dist<=24)),('interior',base&(dist>24))]:
   z=s[mask]
   aligned.append(dict(folder=folder,rate=r,scenario=sc,inferred_offset=inferred,group=label,n=len(z),p50=np.median(z),p95=np.percentile(z,95),p99=np.percentile(z,99),p999=np.percentile(z,99.9),max=z.max(),rms=np.sqrt(np.mean(z*z))))
  for i in np.argpartition(s,-30)[-30:][np.argsort(s[np.argpartition(s,-30)[-30:]])[::-1]]:
   peaks.append(dict(folder=folder,rate=r,scenario=sc,step=s[i],sample=ix[i],time=ix[i]/r,distance_to_edit=d[i],distance_to_note=nd[i]))
for file,rs in [('step-distributions.csv',rows),('largest-steps.csv',peaks),('inferred-delay-step-distributions.csv',aligned)]:
 with (out/file).open('w',newline='') as f:
  w=csv.DictWriter(f,fieldnames=list(rs[0]));w.writeheader();w.writerows(rs)
for row in rows:
 if row['scenario']==44:print(row)
for row in peaks[:6]:print(row)
