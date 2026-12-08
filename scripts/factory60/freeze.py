from pathlib import Path
import collections,hashlib,importlib.util,json,zipfile
ROOT=Path(__file__).resolve().parents[2]
s=importlib.util.spec_from_file_location('b',ROOT/'scripts/anthem-bank/build.py');b=importlib.util.module_from_spec(s);s.loader.exec_module(b)
out=ROOT/'native-vst3/Presets/Factory60';rows=json.loads((out/'Recipes.json').read_text());assert len(rows)==60
b.build(rows,out/'Infinity_Factory_60.zip',True,bank_id='factory60',bank_name='INFINITY Factory 60')
with zipfile.ZipFile(out/'Infinity_Factory_60.zip') as z:j=json.loads(z.read('Bank.json'))
j.update(active_presets=60,categories=dict(collections.Counter(r['category'] for r in rows)),bank_sha256=hashlib.sha256((out/'Infinity_Factory_60.zip').read_bytes()).hexdigest())
(out/'Catalogue.json').write_text(json.dumps(j,indent=2)+'\n')
lines=['# Infinity — Factory 60','', '60 original sounds, grouped by role. All six performance controls are assigned. ENERGY adds harmonic character, WIDTH opens the field and SPACE adds filtered ambience. OPEN/COLOUR/BODY offer patch-specific tonal shaping; the pianos use TONE/TOUCH/BODY.','', 'The older untouched factory bank is replaced. Your saved edits and files are retained. The 100 editable arp patterns remain available separately; new sounds select Held Chord harmony so patterns fit the chord you play.','']
category=None
for i,r in enumerate(rows,1):
 if r['category']!=category:category=r['category'];lines += ['## '+category,'']
 lines += [f"**{i:02d}. {r['name']}** — {r['description']}",'']
lines+=['## Piano touch and playing range','','The concert and dream grand pianos use eleven key positions and three velocity layers. Ivory Coastline uses their soft strikes; Rave Conservatoire uses a separately balanced digital piano and a subtle fundamental layer. Try soft, medium and firm velocities. TOUCH changes velocity response and release; TONE shapes the filter and upper EQ. SPACE changes the ambience. Acoustic source recordings are limited to six seconds per key/layer; this is a compact synthesiser instrument rather than a full dedicated concert-piano library.','','## Sound-design references','','Dream Boulevard: Robert Miles / Children-inspired dream-trance piano. Detroit Porcelain: Jeff Mills-inspired percussive techno piano. The remaining names describe original sound roles; they are not official artist recreations. Read RESEARCH.md for the design sources and SAMPLE_CREDITS.md for recording licences.']
(ROOT/'docs/factory60/GUIDE.md').write_text('\n'.join(lines)+'\n')
owner=['Infinity Factory 60 — owner reference list','']
owner += [f"{i:02d}. {r['name']} — {r['private_inspiration']}" for i,r in enumerate(rows,1)]
Path('/workspace/work/infinity-0914/OWNER_INSPIRATIONS.txt').write_text('\n'.join(owner)+'\n')
print(j['categories'],j['bank_sha256'])
