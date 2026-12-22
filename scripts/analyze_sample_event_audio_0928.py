"""Native-audio event probe for SampleClickStress-draft.h (not a final gate).
Compare globally RMS-matched signals and retain metrics by known event.
The smooth registered synthetic sample permits high-frequency impulse
probes; the metric is not suitable for arbitrary percussive source files.
Oversampler delay is not assumed zero: the event window includes 10 ms.
Actual audio files need to come from identical native harness runs.
"""
import argparse,json,math,pathlib,re,wave
import numpy as np
pat=re.compile(r'render-sample-(\d+)-(\d+)-(-\d+)-(\d+)-(\d+)\.wav\Z')
def read(p):
 with wave.open(str(p),'rb') as f:
  assert f.getsampwidth()==3 and f.getnchannels()==2
  rate=f.getframerate(); raw=np.frombuffer(f.readframes(f.getnframes()),np.uint8).reshape(-1,3)
  x=raw[:,0].astype('int32')|(raw[:,1].astype('int32')<<8)|(raw[:,2].astype('int32')<<16)
  return rate,((x^0x800000)-0x800000).reshape(-1,2)/8388608.
def rms(x):return float(np.sqrt(np.mean(x*x)))
def events(rate,block,scenario):
 if scenario in (29,30):
  return [('initial start',0),('first release',rate//4),('retrigger #1',3*rate//4),('second release',rate),('retrigger #2',3*rate//2),('final release',2*rate)]
 if scenario==31:
  return [('initial start',0),('force trim start clamp',block*((rate//4)//block)),('force end clamp',block*((rate//2)//block)),('trim and reverse',block*((3*rate//4)//block)),('note off',rate)]
 if scenario in (35,36):
  return [('initial start',0),('reverse only',block*((rate//4)//block)),('return forward',block*((7*rate//20)//block)),('reverse again',block*((3*rate//4)//block)),('note off',rate)]
 assert scenario==32
 return [('first chord',0),('second chord',rate//8),('third chord',2*rate//8),('fourth chord, steal',3*rate//8),('all releases',3*rate//2)]
def stats(y,rate,frame):
 # Difference sample n corresponds to y[n+1]-y[n]; second diff at n+1.
 d=np.abs(np.diff(y,axis=0)); dd=np.abs(np.diff(y,n=2,axis=0))
 lo=max(0,frame-int(.001*rate));hi=min(len(dd),frame+int(.010*rate))
 # Pre-event reference excludes event guard. For the first event, no prior sound.
 pl=max(0,frame-int(.035*rate));ph=max(0,frame-int(.002*rate))
 assert hi>lo
 local=max(1e-12,float(np.max(np.abs(y[lo:hi]))));p=float(np.max(dd[lo:hi]))
 ref=float(np.quantile(dd[pl:ph],.999)) if ph>pl else None
 return dict(max_step=float(np.max(d[lo:hi])),max_second_difference=p,
        p999_second_difference=float(np.quantile(dd[lo:hi],.999)),
        local_signal_peak=local,max_second_difference_db_relative_local_peak=20*math.log10(max(p,1e-15)/local),
        pre_event_p999_second_difference=ref,
        event_to_prior_acceleration_db=20*math.log10(max(p,1e-15)/max(ref,1e-15)) if ref is not None else None,
        window_ms=[-1,10])
def summarize(before,after):
 xfiles={p.name:p for p in before.glob('render-sample-*.wav')};yfiles={p.name:p for p in after.glob('render-sample-*.wav')}
 assert set(xfiles)==set(yfiles) and len(xfiles)==18, "expected all 18 native sample-fixture pairs"
 rows=[]
 for name in sorted(xfiles):
  m=pat.fullmatch(name);assert m
  rate,block,mode,notes,scenario=map(int,m.groups())
  ar,x=read(xfiles[name]);br,y=read(yfiles[name])
  assert ar==br==rate and x.shape==y.shape and rms(x)>0 and rms(y)>0
  gain=rms(x)/rms(y);matched=y*gain
  row=dict(file=name,rate=rate,block=block,notes=notes,scenario=scenario,loop=mode==-1,
           reverse_at_start=scenario==30,rms_gain_db=20*math.log10(gain),before_peak=float(np.max(np.abs(x))),after_peak=float(np.max(np.abs(y))),
           rms_matched_null=rms(x-matched),events=[])
  for label,frame in events(rate,block,scenario):
   base=stats(x,rate,frame);new=stats(matched,rate,frame)
   row['events'].append(dict(label=label,frame=frame,seconds=frame/rate,baseline=base,after_level_matched=new,
       acceleration_gain_db=20*math.log10(max(new['max_second_difference'],1e-15)/max(base['max_second_difference'],1e-15))))
  rows.append(row)
 return dict(warning='Event windows are descriptive; steep but intentional source transients can also produce large differences. Do not automatically classify clicks or claim listening. Native traces must separately verify actual full 24 voice sample steal, and note counts. Check raw WAVs and compare discontinuities to natural seam/window reference.',rows=rows)
if __name__=='__main__':
 ap=argparse.ArgumentParser();ap.add_argument('before',type=pathlib.Path);ap.add_argument('after',type=pathlib.Path);ap.add_argument('report',type=pathlib.Path);a=ap.parse_args()
 a.report.write_text(json.dumps(summarize(a.before,a.after),indent=2))
