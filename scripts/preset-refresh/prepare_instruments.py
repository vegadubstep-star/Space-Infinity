"""Prepare named, onset-trimmed user instruments with real keyboard zones.

Original uploads are retained untouched. The shipping ZIP uses Infinity names,
24-bit PCM, no time stretching, and only loads recordings for the chosen preset.
"""
from pathlib import Path
import argparse, collections, hashlib, io, json, math, wave, zipfile
import numpy as np
from scipy import signal
from inspect_uploads import audio

ROOT=Path(__file__).resolve().parents[2]
NAMES=['Prism','Arclight','Solar','Cobalt','Radiant','Chrome','Northern','Gravity','Aurora','Mirage','Voltage','Halo','Stellar','Ion','Nova','Polar','Ember','Crystal','Horizon','Vortex','Lucent','Neon','Lunar','Meteor','Spectrum','Sapphire','Photon','Vertex','Glacier','Orbit','Meridian']

def pcm24(sr,x):
    raw=np.round(np.clip(x,-1,1)*8388607).astype('<i4').view(np.uint8).reshape(-1,4)[:,:3].tobytes()
    out=io.BytesIO()
    with wave.open(out,'wb') as w:w.setnchannels(x.shape[1]);w.setsampwidth(3);w.setframerate(sr);w.writeframes(raw)
    return out.getvalue()

def pitch(sr,x,nominal):
    # Filename octaves vary among sample packs. Select the octave by a measured
    # harmonic score while respecting the explicitly labelled pitch class.
    mono=x.mean(axis=1);start=min(len(mono)//4,int(sr*.08));s=mono[start:start+int(sr*.22)]
    n=2**int(np.ceil(np.log2(max(8192,len(s)*2))));mag=abs(np.fft.rfft(s*np.hanning(len(s)),n));f=np.fft.rfftfreq(n,1/sr)
    keys=[nominal-12,nominal,nominal+12];scores=[];fundamentals=[]
    for key in keys:
        hz=440*2**((key-69)/12);fundamentals.append(float(np.max(mag[max(0,np.searchsorted(f,hz*.98)):max(1,np.searchsorted(f,hz*1.02)+1)])));scores.append(sum(np.max(mag[max(0,np.searchsorted(f,hz*h*.985)):max(1,np.searchsorted(f,hz*h*1.015)+1)])/h for h in range(1,9)))
    # A strong second harmonic must not promote the root by an octave. Require
    # a meaningful fundamental before considering harmonic-sum support.
    for key,fundamental,score in zip(keys,fundamentals,scores):
        if fundamental>=max(fundamentals)*.16 and score>=max(scores)*.45:return key
    return keys[int(np.argmax(scores))]

def prepare(row,metrics):
    sr,x=audio(row['path']);level=np.sqrt(np.mean(x*x,axis=1));window=max(1,int(sr*.005));env=np.sqrt(signal.convolve(np.mean(x*x,axis=1),np.ones(window)/window,mode='same'))
    audible=np.flatnonzero(env>max(1e-4,float(env.max())*.015));start=max(0,int(audible[0])-int(sr*.0015));last=min(len(x),int(audible[-1])+int(sr*.008));x=x[start:last].copy()
    # A short entry fade suppresses an arbitrary cut without softening the
    # musical attack. The original transient is otherwise retained.
    fade=min(int(sr*.0007),len(x)//8);x[:fade]*=np.linspace(0,1,fade)[:,None]
    tail=min(int(sr*.003),len(x)//8);x[-tail:]*=np.linspace(1,0,tail)[:,None]
    root=metrics['estimated_root']
    if row['kind'] in ('jp-lead','piano'):
        nominal=(int(row['name'].split('C')[1])+1)*12;root=pitch(sr,x,nominal)
    # Preserve source gain; measured native preset calibration is separate.
    loop_start=min(len(x)-2,max(int(sr*.12),int(len(x)*.12)));loop_end=max(loop_start+1,int(len(x)*.80))
    # Choose the calmest substantial sustain region, avoiding decay/silent tails.
    if row['kind'] in ('choir','lead','jp-lead'):
        duration=min(int(sr*.65),len(x)//3);best=None
        for at in range(int(sr*.08),max(int(sr*.08)+1,len(x)-duration-int(sr*.15)),max(1,int(sr*.04))):
            chunk=env[start+at:start+at+duration];r=float(np.mean(chunk))
            if r<env.max()*.28:continue
            score=float(np.std(chunk)/max(1e-9,r))
            if best is None or score<best[0]:best=(score,at,at+duration)
        if best:_,loop_start,loop_end=best
    return sr,x,root,loop_start,min(len(x)-1,loop_end),start

def main():
    p=argparse.ArgumentParser();p.add_argument('manifest',type=Path);p.add_argument('analysis',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
    rows=json.loads(a.manifest.read_text())['audio'];metrics={(r['kind'],r['name']):r for r in json.loads(a.analysis.read_text())['audio']};groups=collections.defaultdict(list)
    for row in rows:
        key=(row['kind'],row['name'].split()[0]);groups[key].append(row)
    report=[];a.out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(a.out,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
        for (kind,index),members in sorted(groups.items()):
            number=int(index);title=NAMES[(number-1)%len(NAMES)]
            name=f'Infinity {title} '+{'choir':'Choir','lead':'Edge','jp-lead':'Stack','piano':'Keys'}[kind]
            ident='Refresh_'+{'choir':'Choir','lead':'Edge','jp-lead':'Stack','piano':'Keys'}[kind]+f'_{number:02d}';zones=[]
            prepared=[(row,prepare(row,metrics[(kind,row['name'])])) for row in members]
            octave_offset=None
            if kind in ('jp-lead','piano'):
                offsets=[result[2]-(int(row['name'].split('C')[1])+1)*12 for row,result in prepared]
                octave_offset=int(round(float(np.median(offsets))/12))*12
            for row,(sr,x,root,loop_start,loop_end,start) in prepared:
                if octave_offset is not None:root=(int(row['name'].split('C')[1])+1)*12+octave_offset
                filename=f'{ident}_{root}.wav'
                # Two labelled octaves may actually be the same source pitch.
                # Keep the closer labelled recording instead of overlapping.
                if any(z['root']==root for z in zones):continue
                data=pcm24(sr,x);archive.writestr(filename,data)
                zones.append(dict(root=root,file=filename,frames=len(x),sample_rate=sr,loop_start=loop_start,loop_end=loop_end,trim_seconds=start/sr,source=row['name'],sha256=hashlib.sha256(data).hexdigest()))
            zones.sort(key=lambda z:z['root']);sfz=[]
            for i,z in enumerate(zones):
                low=0 if i==0 else (zones[i-1]['root']+z['root'])//2+1;high=127 if i==len(zones)-1 else (z['root']+zones[i+1]['root'])//2
                sfz.append(f'<region> sample={z["file"]} lokey={low} hikey={high} pitch_keycenter={z["root"]} loop_mode=loop_continuous loop_start={z["loop_start"]} loop_end={z["loop_end"]} ampeg_release=0.12')
                z.update(low=low,high=high)
            archive.writestr(ident+'.sfz','\n'.join(sfz)+'\n');report.append(dict(id=ident,name=name,kind=kind,number=number,zones=zones))
    folder=ROOT/'docs/preset-refresh';folder.mkdir(exist_ok=True);(folder/'INSTRUMENTS.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'Prepared {len(report)} named instruments / {sum(len(r["zones"]) for r in report)} keyboard zones; {a.out.stat().st_size} ZIP bytes')

if __name__=='__main__':main()
