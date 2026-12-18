import pathlib,struct,sys
out=pathlib.Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
def vlq(v):
    b=[v&127];v>>=7
    while v:b.append(128|(v&127));v>>=7
    return bytes(reversed(b))
def write(name,bpm,notes):
    events=[(0,b'\xff\x51\x03'+round(60000000/bpm).to_bytes(3,'big'))]
    for start,duration,key,vel in notes:events.extend([(start,bytes([144,key,vel])),(start+duration,bytes([128,key,0]))])
    events.sort(key=lambda e:(e[0],0 if e[1][0]==128 else 1))
    last=0;data=b''
    for t,e in events:data+=vlq(t-last)+e;last=t
    data+=b'\x00\xff\x2f\x00'
    (out/(name+'.mid')).write_bytes(b'MThd'+struct.pack('>IHHH',6,0,1,480)+b'MTrk'+struct.pack('>I',len(data))+data)
riff=[0,7,12,10,7,3,5,7,0,0,12,10,7,3,2,0]
for bpm in (138,140,150,160,165):
    write(f'{bpm}-melody-pluck',bpm,[(i*120,150 if i%4==3 else 91,60+n,117 if i%4==0 else 95) for i,n in enumerate(riff)])
    write(f'{bpm}-rolling-bass',bpm,[(i*120,91,40+n,119 if i%4==0 else 95) for i,n in enumerate([0,0,7,0,3,0,0,5,0,0,7,0,12,7,3,0])])
    write(f'{bpm}-offbeat',bpm,[(240+i*480,190,40+[0,0,3,7][i%4],110) for i in range(8)])
    write(f'{bpm}-pad-overlap',bpm,[(ch*1440,1560,60+n,95+i*3) for ch,notes in enumerate([[0,3,7,12],[-4,0,3,7],[-5,-1,2,7]]) for i,n in enumerate(notes)])
    write(f'{bpm}-stabs',bpm,[(240+hit*480,115,60+n,105+hit*3) for hit in range(4) for n in (0,3,7)])
print('25 original tempo-specific MIDI tests generated')
