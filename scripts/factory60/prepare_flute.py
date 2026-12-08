"""Anchor the flute centre; the stereo hall supplies width without mic drift."""
from pathlib import Path
import hashlib, importlib.util, io, json, struct, wave, zipfile, xml.etree.ElementTree as ET
import numpy as np
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('b',ROOT/'scripts/anthem-bank/build.py');b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)
regions=json.loads((ROOT/'docs/factory60/Refresh_Flute60.json').read_text())['zones']
x=ET.Element('PARAMETERS',sampleName='Infinity Flute');mapping=ET.SubElement(x,'SAMPLE_MAP',version='1');proof=[]
with zipfile.ZipFile(ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip') as z:
 for i,r in enumerate(regions):
  source=z.read(r['file'])
  with wave.open(io.BytesIO(source)) as w:
   sr=w.getframerate();a=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(np.float64)/32768
  # Use the already phase-safe pair's mid. One mono recording avoids local
  # microphone differences becoming an unintended pan as the note changes.
  mid=a.mean(axis=1);pcm=np.clip(np.round(mid*32767),-32768,32767).astype('<i2');stream=io.BytesIO()
  with wave.open(stream,'wb') as w:w.setnchannels(1);w.setsampwidth(2);w.setframerate(sr);w.writeframes(pcm.tobytes())
  data=stream.getvalue();ET.SubElement(mapping,'ASSET',wav=b.juce_base64(data))
  ET.SubElement(mapping,'REGION',asset=str(i),low=str(r['low']),high=str(r['high']),root=str(r['root']),velLow='1',velHigh='127',offset='0',end=str(len(a)-1),loop='0',loopStart='0',loopEnd=str(len(a)-1),tune='0',volume='0',pan='0')
  proof.append(dict(root=r['root'],source_sha256=hashlib.sha256(source).hexdigest(),sha256=hashlib.sha256(data).hexdigest(),channels=1,frames=len(a),sample_rate=sr))
xml=ET.tostring(x,encoding='utf-8');out=ROOT/'native-vst3/Presets/Factory60/Instruments/Infinity_Centred_Flute.sipreset';out.write_bytes(struct.pack('<II',0x21324356,len(xml))+xml+b'\0')
(ROOT/'docs/factory60/FLUTE_PROVENANCE.json').write_text(json.dumps(dict(source='VSCO 2 Community Edition, CC0, four prepared recordings from Pack60',changes='Stable mono centre from the prepared phase-safe mid; stereo width remains available from diffusion and ambience.',state_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),zones=proof),indent=2)+'\n')
print(out,out.stat().st_size)
