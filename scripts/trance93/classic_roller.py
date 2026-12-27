"""Create an independent original classic rolling bass bank for Infinity 0.9.28.
No song notes, samples, patch dumps or third-party bank data are used.
Exact previous 26-pad warm-core archive is only a parameter schema/state template.
"""
from pathlib import Path
import sys,json,zipfile,hashlib,argparse
sys.path.insert(0,str(Path(__file__).resolve().parent))
from author import state,sha,parse,binary
from recipes import R,Recipe,O
CONFIG=[
 ('R01','Classic Roller','Gearshift Low',Recipe('classic warm short rolling full bass',O('Saw',db=-3),O('Pulse',1,db=-10),.31,5,350,.10,2.8,.068,.18,.0025,.095,.50,.023,25,.065,.19,17.5,0,'dry')),
 ('R02','Classic Roller Mid','Rolling Voltage',Recipe('classic high-passed rolling saw midbass layer',O('Saw',db=-4),O('Round',1,t=3,c=3,width=.12,db=-10),.29,5,550,.12,2.65,.071,.22,.002,.092,.46,.022,140,.09,.20,19.0,0,'dry')),
 ('R03','Classic Roller Sub','Kick Pocket',Recipe('classic solid mono sub bass layer',O('Sine',db=-2),O('Tri',db=-15),.20,4,340,.015,.35,.078,.78,.004,.11,.77,.025,0,.0,.04,10,0,'dry')),
]
BASE='3993814afbf53dbd9507984fe54de30d7e850dc4b360070013037f9342e923b1'
BANK='OT_Classic_Roller'
def main(src:Path,out:Path):
 assert sha(src.read_bytes())==BASE
 out.parent.mkdir(parents=True,exist_ok=True)
 rows=[];files={};params={}
 with zipfile.ZipFile(src) as z:
  m={v['name']:v for v in json.loads(z.read('Bank.json'))['presets']}
  for patchid,name,template,recipe in CONFIG:
   R[name]=recipe
   row=m[template];old=z.read(row['file']);assert sha(old)==row['sha256']
   data,_=state(old,name,'Bass')
   root=parse(data)
   root.set('presetKey',f'Uuser_{BANK}_{patchid}')
   root.set('presetDisplayName',name)
   root.set('creator','Orbital Trance')
   root.set('tags','Orbital Originals, Bass, Classic Trance, Rolling, '+recipe.role)
   root.set('factoryDescription',recipe.role.capitalize()+'. Original late-90s rolling trance sound design. No copied track content.')
   # A narrower CUTOFF macro for the full bass and mid layer preserves useful travel.
   # The sub is deliberately restrained: no widening, drive, or ambience.
   p={x.get('id'):x for x in root.findall('PARAM')}
   if patchid=='R03':
    for id,value in {'freeMacroDepth1_0':0,'freeMacroDepth1_1':0,'freeMacroDepth1_2':0,'freeMacroDepth0_0':.012,'freeMacroDepth0_1':.025,'freeMacroDepth2_0':.035,'freeMacroDepth2_1':.045}.items():p[id].set('value',str(value))
   else:p['freeMacroDepth0_0'].set('value','.075')
   data=binary(root)
   path=f'Presets/{patchid}.sipreset'
   files[path]=data
   rows.append(dict(id=patchid,file=path,name=name,category='Bass',tags=root.get('tags'),sha256=sha(data)))
   params[name]={k:p[k].get('value') for k in ('wave','osc2Wave','osc1Octave','osc2Octave','osc1Unison','osc2Unison','osc1Width','osc2Width','cutoff','filterMode','filter2Mode','filter2Cutoff','res','filterEnvAmount','filterDecay','filterSustain','attack','ampDecay','ampSustain','release','presetReferenceGain','outputSafety','voiceMode')}
 with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  z.writestr('Bank.json',json.dumps({'format':'SPACE_INFINITY_BANK_V2','minimum_version':'0.9.28','id':BANK,'name':'Orbital Trance - Classic Roller','presets':rows},indent=2))
  for path,data in files.items():z.writestr(path,data)
  z.writestr('Readme.txt','Load Bank in Infinity. Classic Roller is full-range; Mid and Sub are complementary layers. All use original synth programming and are dry by default. Program your own MIDI. Use 1/16 notes with kick space; start at 138 BPM.')
 with zipfile.ZipFile(out) as z:
  assert z.testzip() is None
  assert all(sha(z.read(row['file']))==row['sha256'] for row in rows)
 (out.parent/'CLASSIC_ROLLER_STATE_PROOF.json').write_text(json.dumps(dict(bank_sha256=sha(out.read_bytes()),bank_id=BANK,presets=rows,physical_parameters=params),indent=2)+'\n')
 print('Verified original independent bank',out,sha(out.read_bytes()))
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('base',type=Path);p.add_argument('output',type=Path);a=p.parse_args();main(a.base,a.output)
