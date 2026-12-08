"""Preserve a supplied digital piano as a balanced, self-contained instrument."""
from pathlib import Path
import hashlib,importlib.util,io,json,struct,wave,zipfile,xml.etree.ElementTree as ET
import numpy as np
from scipy import signal
from scipy.io import wavfile
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('b',ROOT/'scripts/anthem-bank/build.py');b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)
original=next(r for r in json.loads((ROOT/'docs/preset-refresh/INSTRUMENTS.json').read_text()) if r['id']=='Refresh_Keys_01')
items=[];provenance=[]
with zipfile.ZipFile(ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack29.zip') as z:
 for region in original['zones']:
  data=z.read(region['file']);sr,a=wavfile.read(io.BytesIO(data));a=a.astype(float)/2147483648
  peak=np.max(np.abs(a));idx=np.flatnonzero(np.max(np.abs(a),axis=1)>max(1e-5,.002*peak));start=max(0,int(idx[0]) -int(sr*.001));a=a[start:]
  a=signal.sosfilt(signal.butter(2,12,fs=sr,btype='highpass',output='sos'),a,axis=0)
  l,r=a[:,0],a[:,1];balance=(np.sum(l*l)/np.sum(r*r))**.25;l=l/balance;r=r*balance
  corr=float(np.sum(l*r)/np.sqrt(np.sum(l*l)*np.sum(r*r)));mid=.5*(l+r) if corr>=.2 else l.copy();side=.5*(l-r);side-=np.sum(mid*side)/np.sum(mid*mid)*mid
  side*=min(1,float(np.sqrt(.063*np.sum(mid*mid)/max(1e-30,np.sum(side*side)))));a=np.column_stack((mid+side,mid-side))
  fade=min(int(sr*.03),len(a)//8);a[-fade:]*=np.linspace(1,0,fade)[:,None]
  items.append((region,a,sr));provenance.append(dict(root=region['root'],source_sha256=hashlib.sha256(data).hexdigest(),trim_frames=start,source_correlation=corr,centre_source='pair' if corr>=.2 else 'direct_left'))
scale=.82/max(np.abs(a).max() for _,a,_ in items);x=ET.Element('PARAMETERS',sampleName='Infinity Digital Piano');mapping=ET.SubElement(x,'SAMPLE_MAP',version='1')
for i,(region,a,sr) in enumerate(items):
 rng=np.random.default_rng(4381+i);pcm=np.clip(np.round(a*scale*8388607+rng.random(a.shape)-rng.random(a.shape)),-8388608,8388607).astype('<i4');pcm[-1]=0
 raw=pcm.astype('<i4').view('u1').reshape(-1,4)[:,:3].tobytes();stream=io.BytesIO()
 with wave.open(stream,'wb') as w:w.setnchannels(2);w.setsampwidth(3);w.setframerate(int(sr));w.writeframes(raw)
 audio=stream.getvalue();ET.SubElement(mapping,'ASSET',wav=b.juce_base64(audio));ET.SubElement(mapping,'REGION',asset=str(i),low=str(region['low']),high=str(region['high']),root=str(region['root']),velLow='1',velHigh='127',offset='0',end=str(len(a)-1),loop='0',loopStart='0',loopEnd=str(len(a)-1),tune='0',volume='0',pan='0')
 provenance[i].update(sha256=hashlib.sha256(audio).hexdigest(),frames=len(a),sample_rate=int(sr),gain_applied=scale)
xml=ET.tostring(x,encoding='utf-8');out=ROOT/'native-vst3/Presets/Factory60/Instruments/Infinity_Digital_Piano.sipreset';out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(struct.pack('<II',0x21324356,len(xml))+xml+b'\0')
(ROOT/'docs/factory60/DIGITAL_PIANO_PROVENANCE.json').write_text(json.dumps(dict(source='Owner-supplied JP8000 piano recordings already available in the project',licence='Owner supplied',changes='Silence trim, 12 Hz rumble removal, phase-safe microphone balance, shared level normalisation, dithered 24-bit PCM',state_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),zones=provenance),indent=2)+'\n')
print(out, out.stat().st_size)
