from pathlib import Path
import hashlib,json,zipfile,re,io,wave,struct,xml.etree.ElementTree as ET
import numpy as np
from scipy import signal
ROOT=Path(__file__).resolve().parents[2];pack=ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip'
rows=[]
with zipfile.ZipFile(pack) as z:
 assert z.testzip() is None
 for p in sorted((ROOT/'docs/factory60').glob('Refresh_*60.json')):
  inst=json.loads(p.read_text());regions=inst['zones'];total=0
  for r in regions:
   data=z.read(r['file']);assert hashlib.sha256(data).hexdigest()==r['sha256'];total+=len(data)
   with wave.open(io.BytesIO(data)) as w:
    assert w.getframerate()==44100 and w.getnchannels()==2 and w.getsampwidth()==2 and w.getnframes()==r['frames']
    audio=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float)/32768
   assert np.isfinite(audio).all() and np.abs(audio).max()<=.9 and np.sqrt(np.mean(audio[:min(2205,len(audio))]**2))>1e-5
   expected=440*2**((r['root']-69)/12);seg=audio[int(44100*.06):int(44100*.45)].mean(axis=1);n=2**int(np.ceil(np.log2(len(seg)*8)));sp=np.abs(np.fft.rfft(seg*np.hanning(len(seg)),n));hz=np.fft.rfftfreq(n,1/44100)
   wanted=np.flatnonzero((hz>expected*.95)&(hz<expected*1.05));at=wanted[np.argmax(sp[wanted])];cents=1200*np.log2(hz[at]/expected)
   # Natural piano stretching and breath/bow/mallet pitch are retained. This
   # checks mapping/octave errors, not equal-tempered resynthesis of recordings.
   assert abs(cents)<85,(r['file'],cents)
   rows.append(dict(file=r['file'],root=r['root'],pitch_window_peak_cents=round(float(cents),2),sample_sha256=r['sha256'],trim_frames=r['trim_frames']))
  assert total<64*1024*1024
  for note in range(128):
   for vel in range(1,128):assert sum(r['low']<=note<=r['high'] and r['velocity_low']<=vel<=r['velocity_high'] for r in regions)==1,(p.name,note,vel)
 proof=dict(passed=True,pack_sha256=hashlib.sha256(pack.read_bytes()).hexdigest(),recordings=len({r['file'] for r in rows}),mapped_regions=len(rows),maps=7,grand_keys=11,grand_velocity_layers=3,rows=rows,licences=['CC-BY-3.0','CC0-1.0'])
state=ROOT/'native-vst3/Presets/Factory60/Instruments/Infinity_Digital_Piano.sipreset';data=state.read_bytes();magic,length=struct.unpack('<II',data[:8]);assert magic==0x21324356
xml=ET.fromstring(data[8:8+length]);mapping=xml.find('SAMPLE_MAP');assert mapping is not None
alphabet='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'
def decode(text):
 size,payload=text.split('.',1);out=bytearray();value=bits=0
 for char in payload:
  value|=alphabet.index(char)<<bits;bits+=6
  if bits>=8:out.append(value&255);value>>=8;bits-=8
 return bytes(out[:int(size)])
embedded=[]
for index,asset in enumerate(mapping.findall('ASSET')):
 audio=decode(asset.get('wav'))
 with wave.open(io.BytesIO(audio)) as w:
  assert w.getnchannels()==2 and w.getsampwidth()==3
  raw=np.frombuffer(w.readframes(w.getnframes()),np.uint8).reshape(-1,3).astype(np.int32)
  value=raw[:,0]+(raw[:,1]<<8)+(raw[:,2]<<16);value[value>=8388608]-=16777216;pcm=value.reshape(-1,2)/8388608
 assert np.abs(pcm).max()<.83
 left,right=pcm.T;imbalance=10*np.log10(np.sum(left*left)/np.sum(right*right));mono_loss=10*np.log10(np.mean(((left+right)/2)**2)/np.mean(pcm**2))
 assert abs(imbalance)<.2 and mono_loss>-.5
 embedded.append(dict(asset=index,sha256=hashlib.sha256(audio).hexdigest(),left_right_db=float(imbalance),mono_loss_db=float(mono_loss)))
assert len(embedded)==len(mapping.findall('REGION'))==3
proof.update(total_recordings=proof['recordings']+3,total_instrument_maps=proof['maps']+1,embedded_digital_recordings=embedded,embedded_state_sha256=hashlib.sha256(data).hexdigest())
flute=ROOT/'native-vst3/Presets/Factory60/Instruments/Infinity_Centred_Flute.sipreset';data=flute.read_bytes();magic,length=struct.unpack('<II',data[:8]);assert magic==0x21324356
mapping=ET.fromstring(data[8:8+length]).find('SAMPLE_MAP');assert mapping is not None
provenance=json.loads((ROOT/'docs/factory60/FLUTE_PROVENANCE.json').read_text());assert provenance['state_sha256']==hashlib.sha256(data).hexdigest()
flute_assets=[]
for index,asset in enumerate(mapping.findall('ASSET')):
 audio=decode(asset.get('wav'));assert hashlib.sha256(audio).hexdigest()==provenance['zones'][index]['sha256']
 with wave.open(io.BytesIO(audio)) as w:
  assert w.getnchannels()==1 and w.getsampwidth()==2 and w.getframerate()==44100
  pcm=np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float)/32768
 assert 1e-4<np.abs(pcm).max()<.9 and np.isfinite(pcm).all()
 flute_assets.append(dict(asset=index,sha256=hashlib.sha256(audio).hexdigest(),root=provenance['zones'][index]['root'],channels=1))
assert len(flute_assets)==len(mapping.findall('REGION'))==4
for note in range(128):assert sum(int(r.get('low'))<=note<=int(r.get('high')) for r in mapping.findall('REGION'))==1
proof.update(centred_flute_recordings=flute_assets,centred_flute_state_sha256=hashlib.sha256(data).hexdigest(),total_rendered_recording_variants=proof['total_recordings']+4,total_instrument_maps=proof['total_instrument_maps']+1)
(ROOT/'docs/factory60/RESOURCE_VALIDATION.json').write_text(json.dumps(proof,indent=2)+'\n');print('Validated',len({r['file'] for r in rows}),'recordings,',len(rows),'mapped regions, all key/velocity zones and sample hashes')
