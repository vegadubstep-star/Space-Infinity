"""Illustrative mix-context measurements, not producer listening approval."""
import argparse,wave,json,math
from pathlib import Path
import numpy as np
p=argparse.ArgumentParser();p.add_argument('audit',type=Path);p.add_argument('output',type=Path);p.add_argument('--renders',default='Final');p.add_argument('--all-roles',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
render_folder=a.audit/a.renders
rows=json.loads((render_folder/'bank_201.json').read_text());byid={r['id']:r for r in rows};records=[];rng=np.random.default_rng(20261206)
def load(file):
 with wave.open(str(file),'rb') as w:
  sr=w.getframerate();assert w.getsampwidth()==3 and w.getnchannels()==2;raw=np.frombuffer(w.readframes(w.getnframes()),np.uint8).reshape(-1,3);q=raw[:,0].astype(np.int32)|(raw[:,1].astype(np.int32)<<8)|(raw[:,2].astype(np.int32)<<16);q=(q^0x800000)-0x800000
 return sr,q.reshape(-1,2)/8388608
for file in sorted(render_folder.glob('Audition_*.wav')):
 ordinal=int(file.stem.split('_')[-1]);r=byid[200+ordinal]
 if not a.all_roles and 'lead' not in r['metrics']['category'].lower():continue
 newer=a.audit/'Level-Final'/file.name;sr,lead=load(newer if newer.exists() else file);n=len(lead);back=np.zeros(n);time=np.arange(n)/sr
 for start in np.arange(0,n/sr,.5):
  t=time-start;active=(t>=0)&(t<.22);u=t[active];phase=2*np.pi*(48*u+75*.018*(1-np.exp(-u/.018)));back[active]+=.24*np.sin(phase)*np.exp(-u/.055)
 for start in np.arange(.25,n/sr,.5):
  t=time-start;active=(t>=0)&(t<.19);u=t[active];back[active]+=.10*np.sin(2*np.pi*65.406*u)*np.minimum(1,u/.004)*np.minimum(1,(.19-u)/.012)
 for start in np.arange(.125,n/sr,.25):
  t=time-start;active=(t>=0)&(t<.055);u=t[active];noise=rng.standard_normal(len(u));bright=np.diff(noise,prepend=noise[0]);back[active]+=.026*bright*np.exp(-u/.012)
 mix=lead+back[:,None];peak=float(np.max(np.abs(mix)));attenuation=min(1,.94/max(1e-12,peak));mix*=attenuation
 def band_rms(x,lo,hi):
  z=np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0);hz=np.fft.rfftfreq(len(x),1/sr);return float(np.sqrt(np.mean(np.abs(z[(hz>=lo)&(hz<hi)])**2)))
 ratios={name:20*np.log10(max(1e-12,band_rms(lead,lo,hi))/max(1e-12,band_rms(np.repeat(back[:,None],2,axis=1),lo,hi))) for name,lo,hi in [('low',30,180),('body',180,2000),('presence',2000,8000)]}
 dest=a.output/(str(r['id'])+'-Mix.wav');pcm=np.round(np.clip(mix,-1,1)*8388607).astype(np.int32).reshape(-1);raw=np.stack([pcm&255,(pcm>>8)&255,(pcm>>16)&255],axis=1).astype(np.uint8)
 with wave.open(str(dest),'wb') as w:w.setnchannels(2);w.setsampwidth(3);w.setframerate(sr);w.writeframes(raw.tobytes())
 records.append({'preset':r['name'],'key':r['metrics']['key'],'file':dest.name,'backing':'Authored 120 BPM kick, offbeat sine bass and high-passed noise hats.','mix_peak':float(np.max(np.abs(mix))),'mix_bus_static_attenuation_db':20*math.log10(attenuation),'lead_to_backing_band_ratio_db':ratios,'scope':'Spectral context and audition material only. Musical suitability requires listening.'})
(a.output/'MIX-CONTEXT.json').write_text(json.dumps(records,indent=2)+'\n');print('Rendered illustrative contexts:',len(records))
