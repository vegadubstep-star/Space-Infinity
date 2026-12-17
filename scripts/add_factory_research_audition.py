"""Create original genre-specific audition MIDI and embed documentation in the import ZIP."""
from pathlib import Path
import struct, zipfile, json, hashlib, sys
out=Path(sys.argv[1]) if len(sys.argv)>1 else Path('trance-research/Space-Infinity-Factory-Research-Edition.zip')
PPQ=480
def vlq(n):
    assert 0<=n<=0x0fffffff
    b=[n&127];n>>=7
    while n:b.insert(0,(n&127)|128);n>>=7
    return bytes(b)
def clip(name,notes,tempo=160,channel=0):
    es=[]
    for start,duration,note,velocity in notes:
        assert 0<=note<=127 and 0<velocity<=127 and duration>0
        es.extend([(start,1,bytes([0x90|channel,note,velocity])),(start+duration,0,bytes([0x80|channel,note,0]))])
    t=bytes([0,0xff,3])+vlq(len(name))+name.encode()+b'\x00\xff\x51\x03'+round(60000000/tempo).to_bytes(3,'big')+b'\x00\xff\x58\x04\x04\x02\x18\x08'
    last=0
    for pos,_,data in sorted(es):
        t+=vlq(pos-last)+data;last=pos
    t+=vlq(max(0,8*1920-last))+b'\xff\x2f\x00'
    return b'MThd'+struct.pack('>IHHH',6,0,1,PPQ)+b'MTrk'+struct.pack('>I',len(t))+t
roots=[45,41,48,43,45,41,48,43]  # A minor, F, C, G
chords=[[57,60,64,71],[53,57,60,69],[60,64,67,74],[55,59,62,69]]*2
patterns={}
patterns['01-Offbeat-Bass']=[(bar*1920+i*480+240,200,root,108) for bar,root in enumerate(roots) for i in range(4)]
patterns['02-Rolling-Bass']=[(bar*1920+i*480+d,94,root+(12 if d==360 and i%2 else 0),102 if d==120 else 85) for bar,root in enumerate(roots) for i in range(4) for d in (120,240,360)]
patterns['03-Acid-Accent-and-Slide']=[(bar*1920+st*120,du,root+nt,ve) for bar,root in enumerate(roots) for st,du,nt,ve in [(0,85,0,118),(2,150,0,80),(3,95,12,111),(5,82,7,91),(7,156,0,122),(8,102,3,83),(10,82,7,94),(12,150,0,117),(13,105,10,87),(15,85,12,99)]]
patterns['04-Melodic-Lead']=[(bar*1920+i*240,200,n,100 if i%2==0 else 86) for bar,c in enumerate(chords) for i,n in enumerate([c[0]+12,c[2]+12,c[1]+12,c[3],c[2]+12,c[0]+12,c[1]+12,c[2]+12])]
patterns['05-Pluck-Arp']=[(bar*1920+i*120,85,c[(i+[0,1,2,0,3,2,1,0][i%8])%4]+(12 if i%7==0 else 0),86+((i*7)%20)) for bar,c in enumerate(chords) for i in range(16)]
patterns['06-Rave-Chord-Stabs']=[(bar*1920+st*120,90,n,101 if st==2 else 86) for bar,c in enumerate(chords) for st in (2,5,9,14) for n in c[:3]]
patterns['07-Pad-Chords']=[(bar*1920,1800,n,85) for bar,c in enumerate(chords) for n in c]
patterns['08-Kick-Guide']=[(bar*1920+i*480,90,36,115) for bar in range(8) for i in range(4)]
patterns['09-Arp-Held-Chords']=[(bar*1920,1800,n,92) for bar,c in enumerate(chords) for n in c[:3]]
readme="""SPACE INFINITY — FACTORY RESEARCH EDITION
Orbital Trance | 17 December 2026 | Infinity 0.9.22 or later

INSTALL: In Infinity open BANK > IMPORT and select this ZIP directly (do not extract it for import). The same bank ID and SHA-256 history are retained so the importer can update only an unchanged earlier factory patch and preserve protected user edits; existing projects and saved user patches are not intentionally modified. The original installer/0.9.22 download remains untouched. If this is a fresh installation, the bank includes all 101 previous sounds plus 18 newly programmed originals. The original installer may be needed first. No plugin binary is included in this ZIP.

NEW ORIGINALS (18)
Leads: Apex Meridian, Steel Horizon, Afterburner Signal, Euphoric Skyline.
Bass: Kick Pocket, Rolling Voltage, Reactor Reese, Warehouse Motor.
Acid: Corrosive Current, Black Diode.
Plucks: Prism Pluck, Glass Tide.
Stabs: Foundry Hit, Parallel Sparks, Dub Chamber.
Pads: Polar Chorus, Lunar Choir, Nebula Strings.

A/B and audition in FL Studio:
1. Back up your existing preset folder via BANK before importing, or keep the original 0.9.22 package; the importer also backs up factory replacements.
2. Extract only Audition-MIDI if you want to use the clips. Set FL Studio to 160 BPM and import an appropriate MIDI clip into Infinity's piano roll. Use a separate kick sample with the kick guide clip.
3. Use identical MIDI and matched gain for old/new comparison, and disable extra mixer processing. Lower the mixer fader for headroom. Repeat at 150 and 170 BPM, and 138 BPM for uplifting trance. The acid clip contains overlapping notes and varying velocities. Arp-held chords are for internal arp presets.
4. Test mono switch and kick/bass compatibility; bass must not obliterate the kick, and leads must remain intelligible in mono. Try TONE/EDGE/SPACE or BODY macros at zero, half and full.
5. Test 4- and 8-note polyphony at 44.1/48 kHz, 128/256 samples; note maximum FL Studio CPU, underruns, and release-tail behavior. Render before/after on the actual VST3 and compare true peaks and level-matched loudness.
6. New originals use the analogue engine where available. If the latest development engine includes the Signature Sound parameter, A/B at 0% vs about 40–65% for the leads/pads; this bank does not assume this unpublished control is present in 0.9.22.

RESEARCH METHOD
- Classic seven-saw texture: a strong centre, moderate paired detune and varying phase rather than indiscriminate layers. New leads use at most ten active oscillator instances per note and more focused core tone. Roland JP-8000 official product notes; Adam Szabo, How to Emulate the Super Saw (2010) — detune/phase/mix measurements.
- Acid: resonant lowpass, saw/square, fast filter contour, velocity accent proxy, legato note overlap and controlled glide based on Roland's TB-3 technical description and Attack Magazine's acid techno tutorial. Infinity filter/velocity is not claimed to be an exact hardware circuit.
- Techno/hard trance: dry front, short deliberate filter/amp decay on stabs, rhythmic filtered echo, FM-style phase modulation for colour, offbeat MIDI gaps for low-end separation. Parallel chord movements and dub delay can create interest without greater oscillator count.
- Uplifting/fast trance: layered but controlled low-end, lead, pluck and pad roles rather than maxing every sound; genre workflow descriptions from Sonic Academy (James Dymond, Bjorn Akesson). Public course summaries only; paid videos not accessed.
- CPU: preserve single-note bass/acid modes and selectively reduce quieter unison layers and long release tails. No adaptive oversampling or real-time engine code changes in this bank. FX settings edited in the actual embedded SpaceStack rack XML; no third-party assets downloaded.

SOURCES (public material)
https://www.roland.com/uk/products/jp-8000/
https://adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf
https://www.roland.com/uk/products/tb-3/
https://www.attackmagazine.com/technique/tutorials/tearing-acid-techno-bassline-with-synthmaster2/
https://www.attackmagazine.com/technique/synth-secrets/techno-synth-stabs/
https://www.attackmagazine.com/technique/synth-secrets/rumbling-techno-bass-ableton-operator/
https://www.attackmagazine.com/technique/tutorials/the-theory-of-techno-parallel-chord-stabs/
https://www.attackmagazine.com/technique/synth-secrets/dub-techno-synth-chords/
https://www.sonicacademy.com/courses/uplifting-trance-with-james-dymond/tutorial-4-bass
https://www.sonicacademy.com/courses/uplifting-trance-with-bjorn-akesson/tutorial-08-layering-the-lead
https://www.sonicacademy.com/courses/trance-asot-style-with-james-dymond/tutorial-08-plucks-1637

VALIDATION / LIMITS
119 valid binary preset states, 101 preexisting (75 adjusted; 26 preserved byte-for-byte) and 18 new originals. SHA-256 checks, XML/rack parsing, parameter finiteness, keys, ranges for edited core controls, unique configurations, migration history and retained waves/patterns checked programmatically. The total active oscillator-count sum for the original bank dropped from 549 to 486 (11.5%), not a measured CPU percentage. This is a design/structural QA pass, NOT a native Windows rendering or subjective mastering certification. No Windows plug-in was run here. Each new preset still needs actual DAW listening and runtime performance testing. The MIDI clips are original diagnostic phrases, not audio renders.
"""
with zipfile.ZipFile(out, 'a', compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    z.writestr('Documentation/Read-Me.txt',readme)
    for name,ns in patterns.items():z.writestr('Audition-MIDI/'+name+'.mid',clip(name,ns,channel=9 if name=='08-Kick-Guide' else 0))
with zipfile.ZipFile(out) as z:
    assert z.testzip() is None
    bank=json.loads(z.read('Bank.json'))
    assert all(hashlib.sha256(z.read(x['file'])).hexdigest()==x['sha256'] for x in bank['presets'])
    assert len(z.namelist())==len(set(z.namelist()))
    for n in z.namelist():
        if n.endswith('.mid'):
            d=z.read(n); assert d[:4]==b'MThd' and d[14:18]==b'MTrk' and int.from_bytes(d[18:22],'big')==len(d)-22
print(f'Validated {len(bank["presets"])} presets with {len(patterns)} original audition MIDI files. {out.stat().st_size:,} bytes')
