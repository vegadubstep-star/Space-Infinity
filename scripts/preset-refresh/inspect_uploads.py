"""Read user MIDI, PCM WAV and Serum 2 XferJson/CBOR without running file content.

This is an analysis tool, not a claim of Serum sound compatibility. Decoded
parameters are used to author native patches and report unsupported behaviour.
"""
from pathlib import Path
import argparse, collections, hashlib, io, json, math, struct
import numpy as np
from scipy.io import wavfile
from scipy import signal
import zstandard


def cbor(data):
    stream = io.BytesIO(data)
    def read(n):
        b = stream.read(n)
        if len(b) != n: raise ValueError('Truncated CBOR')
        return b
    def item(depth=0):
        if depth > 80: raise ValueError('CBOR nesting limit')
        first = read(1)[0]; major, minor = first >> 5, first & 31
        if major == 7:
            if minor in (20, 21, 22, 23): return {20: False, 21: True, 22: None, 23: None}[minor]
            if minor in (25, 26, 27): return struct.unpack({25:'>e',26:'>f',27:'>d'}[minor],read({25:2,26:4,27:8}[minor]))[0]
            raise ValueError(f'Unsupported CBOR simple value {minor}')
        if minor < 24: length = minor
        elif minor in (24,25,26,27): length = int.from_bytes(read({24:1,25:2,26:4,27:8}[minor]),'big')
        else: raise ValueError('Indefinite CBOR not accepted')
        if major == 0: return length
        if major == 1: return -1-length
        if major in (2,3):
            b = read(length)
            return b if major == 2 else b.decode('utf-8')
        if major == 4: return [item(depth+1) for _ in range(length)]
        if major == 5:
            result = {}
            for _ in range(length):
                key = item(depth+1); result[key] = item(depth+1)
            return result
        if major == 6: return item(depth+1)
        raise ValueError(f'Unsupported CBOR type {major}')
    result = item()
    if stream.tell() != len(data): raise ValueError('Trailing CBOR content')
    return result


def serum(path):
    data = Path(path).read_bytes()
    if data[:9] != b'XferJson\0' or len(data) < 25: raise ValueError('Not XferJson')
    length = struct.unpack_from('<Q',data,9)[0]
    if length > 1024*1024 or 25+length >= len(data): raise ValueError('Invalid metadata length')
    meta = json.loads(data[17:17+length])
    expected, codec = struct.unpack_from('<II',data,17+length)
    if codec != 2 or expected > 64*1024*1024: raise ValueError('Unsupported Serum payload')
    raw = zstandard.ZstdDecompressor().decompress(data[25+length:],max_output_size=expected)
    if len(raw) != expected: raise ValueError('Serum size mismatch')
    return meta, cbor(raw)


def midi(path):
    data = Path(path).read_bytes()
    if data[:4] != b'MThd': raise ValueError('Not MIDI')
    n = int.from_bytes(data[4:8],'big'); fmt,tracks,ppq = struct.unpack('>HHH',data[8:14])
    if ppq & 32768: raise ValueError('SMPTE timing not supported')
    cursor = 8+n; notes=[]; tempi=[]; end=0
    def vlq(buf, pos):
        v=0
        for _ in range(4):
            b=buf[pos];pos+=1;v=(v<<7)|(b&127)
            if not b&128:return v,pos
        raise ValueError('Invalid MIDI VLQ')
    for track in range(tracks):
        if data[cursor:cursor+4]!=b'MTrk': raise ValueError('Missing track')
        size=int.from_bytes(data[cursor+4:cursor+8],'big');buf=data[cursor+8:cursor+8+size];cursor+=8+size
        tick=0;pos=0;running=None;active=collections.defaultdict(collections.deque)
        while pos<len(buf):
            delta,pos=vlq(buf,pos);tick+=delta;status=buf[pos]
            if status&128:pos+=1
            elif running is not None:status=running
            else:raise ValueError('Missing MIDI running status')
            if status==255:
                kind=buf[pos];pos+=1;length,pos=vlq(buf,pos);payload=buf[pos:pos+length];pos+=length
                if kind==81 and length==3:tempi.append([tick/ppq,int.from_bytes(payload,'big')])
                # Meta does not replace channel running status in MIDI files.
                continue
            if status in (240,247):
                length,pos=vlq(buf,pos);pos+=length;running=None;continue
            if status>=240:raise ValueError('Unsupported system event')
            running=status;kind=status>>4;channel=status&15;a=buf[pos];pos+=1;b=0
            if kind not in (12,13):b=buf[pos];pos+=1
            key=(channel,a)
            if kind==9 and b:active[key].append((tick,b))
            elif kind==8 or (kind==9 and not b):
                if active[key]:
                    start,velocity=active[key].popleft();notes.append(dict(start=start/ppq,duration=(tick-start)/ppq,note=a,velocity=velocity,channel=channel,track=track))
        end=max(end,tick/ppq)
        if any(active.values()):raise ValueError('Unclosed MIDI notes')
    notes.sort(key=lambda x:(x['start'],x['note']))
    return dict(format=fmt,ppq=ppq,end_beats=end,tempi=tempi,notes=notes)


def audio(path):
    sr,x=wavfile.read(path)
    if np.issubdtype(x.dtype,np.integer):
        if x.dtype==np.uint8:x=(x.astype(float)-128)/128
        else:x=x.astype(float)/(2**(np.iinfo(x.dtype).bits-1))
    else:x=x.astype(float)
    if x.ndim==1:x=x[:,None]
    if not np.isfinite(x).all() or not x.size:raise ValueError('Invalid audio')
    return sr,x


def audio_metrics(path):
    sr,x=audio(path);mono=x.mean(axis=1);level=np.max(np.abs(x),axis=1);peak=float(level.max())
    if peak<1e-6:raise ValueError('Silent source')
    window=max(1,int(sr*.01));rms=np.sqrt(np.convolve(np.mean(x*x,axis=1),np.ones(window)/window,'same'))
    audible=np.flatnonzero(rms>max(1e-4,rms.max()*.03));start=int(audible[0])
    active=np.flatnonzero(rms>rms.max()*.25);last=int(audible[-1]);steady=int(active[0])
    nfft=8192;_,_,s=signal.stft(mono,sr,nperseg=nfft,noverlap=nfft//2)
    p=np.mean(abs(s)**2,axis=1);freq=np.fft.rfftfreq(nfft,1/sr)
    bins=np.geomspace(30,min(20000,sr*.49),97);spectrum=np.array([np.sum(p[(freq>=lo)&(freq<hi)]) for lo,hi in zip(bins[:-1],bins[1:])]);spectrum=np.sqrt(spectrum/max(1e-30,spectrum.sum()))
    # Harmonic summation with a penalty for missing fundamental; retain confidence.
    segment=mono[steady:min(len(mono),steady+int(sr*.25))];n=2**int(np.ceil(np.log2(max(8192,len(segment)*2))))
    mag=abs(np.fft.rfft(segment*np.hanning(len(segment)),n));f=np.fft.rfftfreq(n,1/sr)
    candidates=np.arange(24,97);scores=[]
    for key in candidates:
        hz=440*2**((key-69)/12);score=sum(float(np.max(mag[max(0,np.searchsorted(f,hz*h*.992)):max(1,np.searchsorted(f,hz*h*1.008)+1)]))/h for h in range(1,9));scores.append(score)
    pitch=int(candidates[np.argmax(scores)])
    return dict(sample_rate=sr,channels=x.shape[1],frames=len(x),seconds=len(x)/sr,sha256=hashlib.sha256(Path(path).read_bytes()).hexdigest(),pcm_sha256=hashlib.sha256(x.astype('<f4').tobytes()).hexdigest(),peak=peak,rms=float(np.sqrt(np.mean(x*x))),onset_seconds=start/sr,steady_seconds=steady/sr,last_seconds=last/sr,estimated_root=pitch,spectrum=spectrum.tolist(),envelope=[float(np.sqrt(np.mean(a*a))) for a in np.array_split(x,32)])


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('manifest',type=Path);parser.add_argument('out',type=Path);args=parser.parse_args();args.out.mkdir(parents=True,exist_ok=True)
    manifest=json.loads(args.manifest.read_text());report={'midi':[],'audio':[]}
    for row in manifest['midi']:report['midi'].append(dict(name=row['name'],**midi(row['path'])))
    for row in manifest['audio']:report['audio'].append(dict(kind=row['kind'],name=row['name'],**audio_metrics(row['path'])))
    (args.out/'UPLOAD_ANALYSIS.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f"Read {len(report['midi'])} MIDI files and {len(report['audio'])} audio sources")
