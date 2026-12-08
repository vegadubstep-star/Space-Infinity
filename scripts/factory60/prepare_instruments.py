"""Acquire licensed recordings; preserve provenance and build portable SFZ resources."""
from pathlib import Path
import concurrent.futures,hashlib,io,json,re,subprocess,urllib.parse,urllib.request,wave,zipfile
import numpy as np
from scipy import signal
ROOT=Path(__file__).resolve().parents[2];WORK=Path('/workspace/work/infinity-0914/instruments');WORK.mkdir(parents=True,exist_ok=True)
SAL='https://raw.githubusercontent.com/sfzinstruments/SalamanderGrandPiano/master/'
VSCO='https://raw.githubusercontent.com/sgossner/VSCO-2-CE/master/'
J=json.loads(Path('/workspace/work/infinity-0914/research/source5.txt').read_text())['tree']
notes={'C':0,'C#':1,'D':2,'D#':3,'E':4,'F':5,'F#':6,'G':7,'G#':8,'A':9,'A#':10,'B':11}
def midi(name):
 m=re.search(r'(C#|D#|F#|G#|A#|[A-G])(-?\d)',name);return (int(m[2])+1)*12+notes[m[1]]
requests=[]
for root in range(36,97,6):
 note=('C' if root%12==0 else 'F#')+str(root//12-1)
 for layer,vel in enumerate((4,9,14)):
  requests.append(dict(map='Refresh_Concert60',root=root,layer=layer,url=SAL+'Samples/'+urllib.parse.quote(note+'v'+str(vel)+'.flac'),licence='CC-BY-3.0',author='Alexander Holm',max_seconds=6))
choices={
 'Refresh_Harp60':('Strings/Harp/',['_C3_','_G3_','_C5_','_G5_','_A6_']),
 'Refresh_Marimba60':('Percussion/Marimba/',['_C2_','_G2_','_C4_','_G4_','_C6_']),
 'Refresh_Flute60':('Woodwinds/Flute/susNV/',['_C3_v1_','_C4_v1_','_C5_v1_','_C6_v1_']),
 'Refresh_Cello60':('Strings/Cello Section/pizzT/',['_B1_v2_RR1','_A2_v2_RR1','_B3_v2_RR1','_G3_v2_RR1']),
 'Refresh_Oboe60':('Woodwinds/Oboe/Sus/',['_A#2_v1_','_D3_v1_','_A#3_v1_','_D4_v1_','_D5_v1_']),
}
for bank,(folder,keys) in choices.items():
 for key in keys:
  files=[x['path'] for x in J if x['path'].startswith(folder) and key in x['path'] and x['path'].endswith('.wav')]
  assert len(files)==1,(bank,key,files)
  requests.append(dict(map=bank,root=midi(files[0])+(0 if bank=='Refresh_Harp60' else 12),layer=0,url=VSCO+urllib.parse.quote(files[0]),licence='CC0-1.0',author='Versilian Studios / VSCO 2 Community Edition',max_seconds=6))
def acquire(row):
 path=WORK/(hashlib.sha256(row['url'].encode()).hexdigest()[:20]+('.flac' if row['url'].endswith('.flac') else '.wav'))
 if not path.exists():path.write_bytes(urllib.request.urlopen(row['url'],timeout=60).read())
 raw=path.read_bytes();row['source_sha256']=hashlib.sha256(raw).hexdigest()
 decoded=subprocess.run(['ffmpeg','-v','error','-i',str(path),'-ar','44100','-ac','2','-t',str(row['max_seconds']),'-f','f32le','pipe:1'],check=True,stdout=subprocess.PIPE).stdout
 a=np.frombuffer(decoded,'<f4').reshape(-1,2).astype(np.float64)
 row['source_octave_convention']='Scientific pitch notation' if row['map'] in ('Refresh_Concert60','Refresh_Harp60') else 'VSCO woodwind/percussion/cello C3 = MIDI 60; mapped up 12 from filename notation'
 # Remove only silent lead-in, retaining 1 ms of pre-attack. A slow instrument's
 # real bow/breath onset stays in place. Fade the edited end; no arbitrary loops.
 power=np.sqrt(np.mean(a*a,axis=1));idx=np.flatnonzero(power>max(2e-4,power.max()*.004));start=max(0,int(idx[0])-44) if len(idx) else 0;a=a[start:]
 cutoff={'Refresh_Concert60':8,'Refresh_Harp60':18,'Refresh_Marimba60':28,'Refresh_Flute60':60,'Refresh_Oboe60':50,'Refresh_Cello60':25}[row['map']]
 row['rumble_filter_hz']=cutoff
 a=signal.sosfilt(signal.butter(2,cutoff,fs=44100,btype='highpass',output='sos'),a,axis=0)
 # Calibrate the microphone pair before quantisation. Keep a direct
 # channel as the centre when summing the pair would cancel its body.
 l,r=a[:,0],a[:,1];el=float(l@l);er=float(r@r)
 balance=(max(el,1e-30)/max(er,1e-30))**.25
 l=l/max(balance,1e-6);r=r*balance
 correlation=float(l@r)/max(1e-30,float(np.sqrt((l@l)*(r@r))))
 mid=.5*(l+r) if correlation>=.2 else l.copy()
 side=.5*(l-r);projection=float(mid@side)/max(1e-30,float(mid@mid));side-=projection*mid
 side_scale=min(1,float(np.sqrt(.063*(mid@mid)/max(1e-30,float(side@side)))))
 side*=side_scale;a=np.column_stack((mid+side,mid-side))
 row['channel_balance_factor']=balance;row['source_correlation']=correlation;row['centre_source']='mic_pair' if correlation>=.2 else 'direct_left';row['side_scale']=side_scale
 n=min(1323,len(a)//10);a[-n:]*=np.linspace(1,0,n)[:,None]
 a[:min(30,len(a))]*=np.linspace(0,1,min(30,len(a)))[:,None]
 row['trim_frames']=start;row['frames']=len(a);row['sample_rate']=44100;row['file']=f"{row['map']}_{row['root']:03d}_L{row['layer']}.wav"
 return row,a
results=list(concurrent.futures.ThreadPoolExecutor(4).map(acquire,requests))
packed={};provenance=[]
for bank in sorted({r['map'] for r,a in results}):
 items=[(r,a) for r,a in results if r['map']==bank];roots=sorted({r['root'] for r,a in items});peak=max(np.max(np.abs(a)) for r,a in items);scale=.82/peak
 lines=['// Original Infinity mapping; recordings credited in ATTRIBUTION.md.'];zones=[]
 for row,a in items:
  a*=scale;data=io.BytesIO()
  rng=np.random.default_rng(int(row['source_sha256'][:16],16));pcm=np.clip(np.round(a*32767+rng.random(a.shape)-rng.random(a.shape)),-32768,32767).astype('<i2');pcm[-1]=0
  with wave.open(data,'wb') as w:w.setnchannels(2);w.setsampwidth(2);w.setframerate(44100);w.writeframes(pcm.tobytes())
  packed[row['file']]=data.getvalue();row['sha256']=hashlib.sha256(data.getvalue()).hexdigest();row['gain_applied']=scale
  at=roots.index(row['root']);lo=0 if at==0 else (roots[at-1]+row['root'])//2+1;hi=127 if at==len(roots)-1 else (row['root']+roots[at+1])//2
  vlo,vhi=((1,54),(55,96),(97,127))[row['layer']] if bank=='Refresh_Concert60' else (1,127)
  lines.append(f"<region> sample={row['file']} lokey={lo} hikey={hi} pitch_keycenter={row['root']} lovel={vlo} hivel={vhi} loop_mode=no_loop")
  zones.append({**row,'low':lo,'high':hi,'velocity_low':vlo,'velocity_high':vhi});provenance.append(row)
 packed[bank+'.sfz']=('\n'.join(lines)+'\n').encode()
 (ROOT/'docs/factory60'/f'{bank}.json').write_text(json.dumps(dict(id=bank,zones=zones),indent=2)+'\n')
notice='''Infinity Factory 60 — recording credits\n\nConcert grand: Salamander Grand Piano v3, Alexander Holm, CC BY 3.0.\nhttps://github.com/sfzinstruments/SalamanderGrandPiano\nhttps://creativecommons.org/licenses/by/3.0/\nInfinity uses a reduced key/velocity selection with floating-point resampling, DC/rumble removal, silent-start trimming, shared instrument-level normalisation before 16-bit conversion, and end fades. Original recording and licence remain credited. No claim of endorsement.\n\nHarp, marimba, flute, pizzicato cello and oboe: VSCO 2 Community Edition, Versilian Studios and contributors, CC0 1.0.\nhttps://github.com/sgossner/VSCO-2-CE\nhttps://creativecommons.org/publicdomain/zero/1.0/\nInfinity supplies its own mapping, silence trim, 18–60 Hz rumble filters, instrument-level normalisation before 16-bit conversion, and end fades.\n'''
# The intimate piano reuses the soft strike recordings across the velocity
# range; amplitude response stays dynamic. No extra or duplicated audio files.
soft=[];lines=[]
for item in json.loads((ROOT/'docs/factory60/Refresh_Concert60.json').read_text())['zones']:
 if item['layer']!=0:continue
 r={**item,'velocity_low':1,'velocity_high':127};soft.append(r)
 lines.append(f"<region> sample={r['file']} lokey={r['low']} hikey={r['high']} pitch_keycenter={r['root']} lovel=1 hivel=127 loop_mode=no_loop")
packed['Refresh_Intimate60.sfz']=('\n'.join(lines)+'\n').encode()
(ROOT/'docs/factory60/Refresh_Intimate60.json').write_text(json.dumps(dict(id='Refresh_Intimate60',zones=soft),indent=2)+'\n')
notice+='\nThe soft-strike Intimate map reuses the lowest-velocity grand recordings. Mic pairs receive static energy balancing and phase-safe mid/side reduction. Floating-point processing precedes instrument-level normalisation and dithered 16-bit conversion.\n'
packed['ATTRIBUTION.md']=notice.encode();packed['PROVENANCE.json']=(json.dumps(provenance,indent=2)+'\n').encode()
for name,path in [('SALAMANDER-LICENSE.txt','/workspace/work/infinity-0914/research/source1.txt'),('VSCO-LICENSE.txt','/workspace/work/infinity-0914/research/extended7.txt')]:packed[name]=Path(path).read_bytes()
out=ROOT/'native-vst3/Samples/Mapped/Infinity_Reference_Pack60.zip'
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for k,v in sorted(packed.items()):z.writestr(k,v)
(ROOT/'docs/factory60/ATTRIBUTION.md').write_text(notice)
print(json.dumps(dict(recordings=len(results),maps=len(choices)+2,bytes=out.stat().st_size,path=str(out)),indent=2))
