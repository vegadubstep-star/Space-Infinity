"""Explicitly authored 16-step scale-degree contours, not random factory generation.
Source JSON is reviewable; generated C++ contains the identical phrases.
"""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
# Five independently written phrases per influence family. Hex characters are scale degrees.
families=[
('Sky Current','Rank 1 - Airwave','Uplifting','0474247435852479 0742957474a97542 0247479b97542470 4797424058a87542 074747249ba97420'),
('Celestial Arc','Gouryella - Gouryella','Uplifting','0479742458974257 0749b97424795874 024797b9a7542470 479b9742024579b7 047a975824795420'),
('Northern Fire','Gouryella - Walhalla','Uplifting','070747492727479b 074707492479b974 07274749047b9754 047907472a797420 070429747b979420'),
('White Horizon','Veracocha - Carte Blanche','Uplifting','02424797b9754240 0427479b74797542 247942407497b975 024579b974247420 02579b7425a87420'),
('Azure Return','System F - Out Of The Blue','Uplifting','047074247497479b 07974742024579b7 047247979b742470 0742479b97427420 02474797b9752474'),
('Signal Dominion','Push - Universal Nation','Anthem','0004007400470497 0040709740474247 0700479400244797 0047049704707247 0007479404972470'),
('Distant Signal','Push - Strange World','Anthem','074274970742479b 02474797047b9754 0479742407a97542 074707492497b975 0479b97407274742'),
('Orbital Cascade','Sasha - Xpander','Progressive','0246428642a86420 0426842a86424642 026428a8642a6420 024862a864206428 06842a8642b86420'),
('Sunset Glass','Energy 52 - Cafe Del Mar','Balearic','0245427542759754 0427542754975420 0254279542754240 0245797542754202 0542754297542074'),
('Aegean Circuit','Three Drives - Greece 2000','Balearic','0442044704420479 0420479742044754 0470442047944254 0442797442042754 042074494207a754'),
('Silver Filament','Cygnus X - Superstring','Anthem','0747472407479754 047479747240479b 0742747974752470 0479747472409754 0747479b97542470'),
('Amber Orbit','Cygnus X - The Orange Theme','Anthem','0245749754275420 0475429754270245 0254797542797420 024579b975427420 0754279427540240'),
('First Light','Age Of Love - The Age Of Love','Progressive','0407040740740474 0470407402470470 0407470404707247 0740470407424704 0470047402970474'),
('Millennium Lift','Binary Finary - 1998','Uplifting','024579b9b9754240 0479b97524797420 024797b975479420 0479b97424589b97 0279b97542479740'),
('Halo Runner','Paul van Dyk - For An Angel','Anthem','0472470749742470 0742749702474974 0247479742749704 0474972470749754 074247970472479b'),
('Coastal Memory','Chicane - Saltwater','Balearic','0240245724579754 0420457542754240 0254275420479754 0245797542042754 0427542097542754'),
('Dream Lantern','Robert Miles - Fable','Dream','0247542079754240 042754279b975420 0245797542047975 075424079b975420 0247542097542479'),
('Desert Spark','Darude - Sandstorm','Hard Trance','0000040070004797 0040007007404794 0007004700247974 0047070004972470 0070004740797420'),
('Cosmic Engine','Cosmic Gate - Exploration Of Space','Hard Trance','0700470074790470 0047079747002470 0700247047970474 0470074797002470 070047970247479b'),
('Steel Sanctuary','Jam & Spoon - Stella','Progressive','0246420742864204 0428642042746420 0264207428642074 0248642076420742 042074286420a864'),
]
scales={'Uplifting':[0,2,3,5,7,8,10],'Anthem':[0,2,3,5,7,8,10],'Progressive':[0,2,3,5,7,9,10],'Balearic':[0,2,3,5,7,8,10],'Dream':[0,2,3,5,7,8,10],'Hard Trance':[0,1,3,5,7,8,10]}
masks=['1111111111111111','1110111111101110','1111111011111010','1101111011011110','1111101111110110','1011011110111110','1110111011101111','1111110111011010','1101101110111011','1111011011110110']
accents=['a686a786a686a78b','a768a676a868a67b','a676a786a678a78b','a868a676a786a67b','a676a868a676a78b']
suffixes=['Flight','Answer','Afterglow','Lift','Resolve']
rows=[]
for family,(name,influence,group,phrases) in enumerate(families):
 scale=scales[group]
 for variant,encoded in enumerate(phrases.split()):
  assert len(encoded)==16,(name,encoded,len(encoded))
  degrees=[int(c,16) for c in encoded];notes=[scale[d%7]+12*(d//7) for d in degrees]
  mask=masks[(family*3+variant)%len(masks)]
  # Sparse variants have a genuine held answer across the following rest.
  gates=[1.0]*16
  for i in range(15):
   if mask[i]=='1' and mask[i+1]=='0':gates[i]=1.8
  gates[15]=.75
  velocity=[round(int(c,16)/11,5) if mask[i]=='1' else 0 for i,c in enumerate(accents[(family+variant)%5])]
  rows.append(dict(name=f'{name} - {suffixes[variant]}',family=name,group=group,influence=influence,notes=notes,velocity=velocity,gates=gates,rate=1 if group=='Dream' and variant==2 else 4 if group=='Balearic' and variant==3 else 2,gate=.48 if group in ('Balearic','Dream') else .38 if group=='Hard Trance' else .72 if group=='Progressive' else .86 if variant==3 else .56,scale=scale))
assert len(rows)==100
# User-requested selective replacements. Keep stable preset indices and the
# remaining authored phrases; saved custom notes are stored separately.
overrides=ROOT/'scripts/trance-arp/USER_REFERENCE_PATTERNS.json'
if overrides.exists():
 for override in json.loads(overrides.read_text()):
  slot=override['slot'];assert 0<=slot<100
  rows[slot]={key:value for key,value in override.items() if key!='slot'}
# Transposition-normalised contours plus rhythm must be unique.
keys=[(tuple(n-r['notes'][0] for n in r['notes']),tuple(v>0 for v in r['velocity'])) for r in rows]
assert len(set(keys))==100
(ROOT/'docs/trance-arp/AUTHORED-PATTERNS.json').write_text(json.dumps(rows,indent=2)+'\n')
lines=['#pragma once','#include <array>','namespace infinity::trancearp {','struct Pattern {const char* name;const char* family;const char* group;std::array<int,16> notes;std::array<float,16> velocity,gates;int rate;float gate;std::array<int,7> scale;};','inline constexpr std::array<Pattern,100> patterns{{']
ints=lambda v:'{'+','.join(map(str,v))+'}'
floats=lambda v:'{'+','.join(f'{x:.5f}f' for x in v)+'}'
for r in rows:lines.append('{'+','.join([json.dumps(r['name']),json.dumps(r['family']),json.dumps(r['group']),ints(r['notes']),floats(r['velocity']),floats(r['gates']),str(r['rate']),str(r['gate'])+'f',ints(r['scale'])])+'},')
lines+=['}};','}']
(ROOT/'native-vst3/Source/TranceArpPatterns.h').write_text('\n'.join(lines)+'\n')
print('100 authored phrases; transposition-normalised pitch/rhythm fingerprints unique')
