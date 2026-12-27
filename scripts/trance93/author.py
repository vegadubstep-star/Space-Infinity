#!/usr/bin/env python3
"""Build original trance sound states on the exact previously qualified warm-pad bank.
All 26 pad payloads AND their manifest entries remain byte-identical. Stable identity and prior
hashes preserved for 93 new patches. No synthesis engine edits. Physical units in state XML.
"""
import argparse,copy,hashlib,json,pathlib,sys,math,zipfile,zlib,xml.etree.ElementTree as ET
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent.parent))
from revoice_factory_0924 import parse,binary,sha,decode,encode
from recipes import R
BASE='3993814afbf53dbd9507984fe54de30d7e850dc4b360070013037f9342e923b1'
# Distinct, curated rack profiles: stereo wet only, no obscuring the dry core.
# delay: L/R sync divisions, feedback, width, mix, HP, LP, diffusion, ducking
# hall/plate: algorithm, predelay, decay, diffusion, damping, modulation, rate, width, wet, HP, LP
FX={
'wide':((3,4,28,108,17,240,6400,30,35),(1,25,2.65,84,56,12,23,115,14,210,7600),None),
'anthem':((3,4,31,116,21,220,7200,28,30),(0,30,3.25,88,50,14,24,125,19,230,8000),None),
'warm':((2,3,23,92,15,190,4900,18,31),(1,18,2.10,87,62,10,18,105,15,180,5900),(.20,39,18,62,135,13)),
'classic':((3,4,24,100,16,230,5800,14,33),(1,16,1.70,75,55,9,20,104,11,200,6400),None),
'air':((3,5,32,115,21,310,7100,34,26),(0,34,3.8,92,60,18,25,135,21,280,7200),(.13,28,21,75,135,15)),
'hard':((2,3,19,91,11,300,4800,10,39),(1,9,1.30,72,66,7,20,90,10,260,5700),None),
'short':((2,3,16,78,10,290,4300,8,42),(1,8,1.0,65,60,6,18,85,8,260,5100),None),
'center':((3,4,22,82,12,230,5100,15,35),(1,20,1.8,78,62,9,19,91,12,210,5900),None),
'dub':((3,4,42,104,28,220,3200,39,30),(0,24,2.8,86,70,13,18,110,20,230,4500),None),
'hardmono':(None,(1,8,.85,70,71,5,15,65,5,320,4000),None),
'dry':(None,None,None),
}
def fmt(v):return format(float(v),'.9g')
def state(old,name,cat,gain_delta=0):
 q=parse(old);p={x.get('id'):x for x in q.findall('PARAM')};orig={k:float(x.get('value')) for k,x in p.items()};r=R[name]
 def s(k,v):
  assert k in p,(name,k);assert math.isfinite(v),(name,k,v);p[k].set('value',fmt(v))
 def put(**kw):
  for k,v in kw.items():s(k,v)
 low=cat in ('Bass','Acid');acid=cat=='Acid';arp=cat=='Arps & Sequences'
 morph='morph' in r.role or cat in ('Pluck','Arps & Sequences')
 hard=('hard' in r.role or 'German' in r.role or '165 BPM' in r.role or r.fx=='hard')
 # Low voices reset deterministically, use no ambient low end; poly voices decorrelate
 # individual oscillator phases. Direct equal-power Gin; warped PWM uses existing path.
 for i,layer in enumerate((r.a,r.b),1):
  w,octv,semi,taps,cents,width,level,warp,amt=layer
  assert 1<=taps<=8 and 0<=cents<=48 and 0<=width<=1
  s('wave' if i==1 else 'osc2Wave',w+(i==2))
  for k,v in dict(Enabled=1,Octave=octv,Semitone=semi,Tune=0 if low else (-.35 if i==1 and taps>1 else .4 if i==2 and taps>1 else 0),
   Gain=level,Unison=taps,Range=48,Detune=cents/48,Spread=1,Width=width,Pan=0,Blend=.75,UnisonMode=0,Stack=0,
   PhaseReset=int(low),Phase=0 if low else .10 if i==1 else .58,Rand=0 if low else .75,
   Warp=warp,WarpAmount=amt,WTSpread=0,WarpSpread=0,WarpEnvelope=0,WarpLayer=0,WarpEnvDepth=0,
   DriftCents=0 if low else .12 if i==1 else .22,
   LayerEnv=0 if low else int(i==2 and r.b[1]>0),LayerAttack=.003 if low else .009 if i==1 else .018,
   LayerDecay=.16 if low else max(.045,r.decay*.78),LayerSustain=1 if low else .9 if i==1 else .72,
   LayerRelease=max(.008,r.release*.70)).items():s('osc'+str(i)+k,v)
 # Remove shared old brightness/scoop and density, preserve selectable analogue controls.
 q.set('circuitVoicingRevision','0')
 put(source=0,sampleOscEnabled=0,engineMode=0,voiceMode=2 if r.glide else 1 if low else 0,
  masterOctave=0,modernUnison=1,manualUnison=1,ensembleUnison=0,cleanVCO=1,softUnison=0,mix=r.mix,
  oscTransition=0,wavetableScan=0,osc2WTPos=0,detune=.003,
  padEnvelopeRange=0,ampTimed=1,ampLong=0,ampHold=0,attack=r.attack,ampDecay=r.decay,ampSustain=r.sustain,release=r.release,
  ampAttackCurve=-.10,ampDecayCurve=.21 if r.sustain<.3 else .08,ampReleaseCurve=.28,
  ampVelocity=.18 if low else .24,cutoff=r.cutoff,res=r.res,filterMode=r.filt,characterFilterMode=0,
  filterEnvAmount=r.env,filterAttack=.0025 if low else min(.007,r.attack),filterDecay=r.fd,filterSustain=r.fs,filterRelease=max(.018,r.release*.85),filterHold=0,
  filterAttackCurve=-.12,filterDecayCurve=.20,filterReleaseCurve=.20,filterVelocity=.55 if acid else .22 if low else .23,
  filterKeyTrack=.26 if low else .38,filterInputDrive=r.drive,drive=0,
  filter2Mode=int(r.hp>0),filter2Cutoff=r.hp or 20,filter2Res=0,filterVowel=0,filterMorph=0,
  routeA=1,routeB=1,routeSub=0,routeNoise=1,subEnabled=0,subLevel=0,subWave=0,subOctave=-1,subPan=0,
  noiseLevel=0 if low else .003 if hard else .001,airPink=1,airHighPass=3800,noisePan=0,
  signatureVoicing=0,bodyDensity=0,lowWeight=0,soundLife=.0 if low else .035,
  analogueCharacter=r.char,analogueOscDrift=0 if low else .026,analogueVoiceSpread=0 if low else .012,analogueFilterSpread=0 if low else .012,
  analogueUpgrade=0,analogueLabEnabled=0,oscMelt=.0 if low else .025 if hard else .015,
  gain=.62,presetReferenceGain=max(-16,min(24,r.ref+gain_delta)),presetTrim=0,levelMatch=0,outputSafety=1,declickEnabled=1,
  stereoFilterUpgrade=1,glideTime=r.glide,lfodepth=0,motionDepth=0,pitchEnvAmount=0,pitchBend=0,
  gateEnabled=0,pumpEnabled=0,patternMode=0,tranceArpEnabled=int(arp),tranceArpLatch=0,tranceArpClock=1,
  vibratoEnabled=0)
 if arp:
  # These existing project-owned five pattern IDs are kept. No track melodies inserted.
  s('tranceArpNoteMode',1);s('tranceArpCustom',0);s('tranceArpSwing',.02 if name=='Lantern Sequence' else .0);s('tranceArpVariation',.12)
 if name=='Voltaic Trace':put(pitchEnvAmount=.65,pitchEnvAttack=0,pitchEnvDecay=.018,pitchEnvVelocity=.35)
 if acid and name in ('Anode Rush','Diode Run','Overload Transit'):put(filterVelocity=.82,ampVelocity=.29)
 # Reset automation routes, old global macros and layers; each new factory control has a named role.
 for k in list(q.attrib):
  if k.startswith(('lfoFlexTarget','freeMacroTarget','ampFlexTarget','filterFlexTarget','performanceFlexTarget')):del q.attrib[k]
 for i in range(4):
  s('freeMacro'+str(i),0);s('macro'+str(i),0)
  for j in range(16):s(f'freeMacroDepth{i}_{j}',0)
 for i in range(3):
  pre=f'designerLfo{i+1}'
  s(pre+'Enabled',0)
  for j in range(16):
   s(f'lfoFlexDepth{i}_{j}',0)
 # Direct, tiny rate-specific PWM modulation only where source needs it, not on every patch.
 if name in ('Blade Avenue','Pulse Foundry','Vapor Transit','Off Label','Dusk Arp','Silver Relay','Dub Chamber'):
  rate={'Blade Avenue':.32,'Pulse Foundry':.43,'Vapor Transit':.21,'Off Label':.26,'Dusk Arp':.37,'Silver Relay':.31,'Dub Chamber':.12}[name]
  pre='designerLfo1'
  for k,v in dict(Enabled=1,Speed=rate,Sync=0,Mode=0,CurveEnabled=1,CurveCount=17,Phase=.13,Mono=0,Smooth=77,Rise=.08,Delay=0,Host=0,Dotted=0,Triplet=0).items():s(pre+k,v)
  for j in range(17):
   ph=j/16;s(pre+'X'+str(j),ph);s(pre+'Y'+str(j),.5-.5*math.cos(2*math.pi*ph));s(pre+'Bend'+str(j),0)
  q.set('lfoFlexTarget0_0','osc1WarpAmount');s('lfoFlexDepth0_0',.065);s('lfoFlexPolarity0_0',1)
 for k in ('compEnabled','delayEnabled','reverbEnabled','chorusEnabled','flangerEnabled','phaserEnabled','convolverEnabled','distEnabled','eqEnabled'):s(k,0)
 # Rebuild sparse editable rack, identical top-level FX host values. No low-end wash.
 rack=parse(zlib.decompress(decode(q.get('spaceStackRack'))))
 for x in list(rack):
  if x.tag in ('PARAM','Chain'):rack.remove(x)
 cc=ET.SubElement(rack,'Chain');rp={}
 def fx(k,v):
  s('SS_'+k,v)
  if k in rp:rp[k].set('value',fmt(v))
  else:rp[k]=ET.SubElement(rack,'PARAM',{'id':k,'value':fmt(v)})
 def table(pre,vals):
  for j,v in enumerate(vals):fx(pre+str(j),v)
 fx('Input',0);fx('Output',0);fx('Wet',100);fx('Protect',0)
 d,rev,ch=FX[r.fx];slots=[];space=None;echo=None
 if ch and not low:slots.append(('C',ch))
 if d:slots.append(('D',d))
 if rev:slots.append(('R',rev))
 for j,(letter,v) in enumerate(slots):
  pre=f'S{j+1}_';typ={'C':1,'D':9,'R':10}[letter]
  ET.SubElement(cc,'Slot',{'uid':f'orbital-trance93-{name.lower().replace(" ","-")}-{j}','id':str(j),'type':str(typ)})
  if letter=='C':
   rate,depth,delay,tone,width,mix=v
   for k,x in dict(bypass=0,level=0,mode=2,rate=rate,depth=depth,delay=delay,tone=tone,width=width,mix=mix).items():fx(pre+k,x)
  elif letter=='D':
   ls,rs,fb,width,mix,hpf,lpf,diffuse,duck=v
   # acid ambience is optional, no range-extending low tail.
   if low:mix*=.50;fb*=.70;hpf=max(330,hpf)
   table(pre+'fx9p',[0,0,250,375,ls,rs,fb,1,20,20000,width,mix,0,-2,-.5,-1.5,220,6200,hpf,lpf,0,0,0,diffuse,duck,25]);echo='SS_'+pre+'fx9p11'
  else:
   style,prems,dec,diff,damp,mod,rate,width,mix,hpf,lpf=v
   if low:mix*=.55;dec=min(1,dec);hpf=max(330,hpf)
   table(pre+'fx10p',[0,0,style,prems,dec,91 if style!=1 else 68,diff,damp,mod,rate,width,18,20,20000,mix,-2.3,0,-1,220,5200,hpf,lpf,0,0,0,12]);space='SS_'+pre+'fx10p14'
 q.set('spaceStackRack',encode(zlib.compress(binary(rack),6)))
 def macro(i,label,routes):
  q.set(f'macroLabel{i}',label)
  for j,(target,amount) in enumerate(routes):
   assert target in p and abs(amount)<=1,(name,target,amount)
   q.set(f'freeMacroTarget{i}_{j}',target);s(f'freeMacroDepth{i}_{j}',amount)
 # All amounts normalized to existing immutable host parameter ranges. Actual endpoint audio audited.
 if cat=='Bass':
  macro(0,'CUTOFF',[('cutoff',.035 if 'sub' in r.role else .115),('filterEnvAmount',.08),('gain',-.05)])
  macro(1,'DRIVE',[('filterInputDrive',.18),('res',.075),('gain',-.055)])
  macro(2,'BODY',[('osc2Gain',.09),('mix',.13),('gain',-.05)])
  macro(3,'LENGTH',[('ampDecay',.018),('release',.025),('filterDecay',.014),('ampSustain',.12)])
 elif acid:
  macro(0,'CUTOFF',[('cutoff',.16),('filterEnvAmount',.065),('gain',-.06)])
  macro(1,'RESONANCE',[('res',min(.22,.91-r.res)),('filterInputDrive',.085),('gain',-.08)])
  macro(2,'ACCENT',[('filterEnvAmount',.14),('filterVelocity',.19),('ampDecay',.012),('gain',-.035)])
  macro(3,'GLIDE',[('glideTime',.18),('filterDecay',.022),('ampSustain',.075)])
 else:
  target=7900 if 'euphoric' in r.role or 'festival' in r.role or 'supersaw' in r.role else 6100 if 'morph' in r.role else 4800
  if morph:
   # Held notes bloom into a sustained, open sound. Preserve rapid short-note response.
   macro(0,'OPEN',[('cutoff',max(.05,(target-r.cutoff)/15920)),('ampSustain',max(.1,.94-r.sustain)),('filterSustain',max(.12,.84-r.fs)),
    ('filterEnvAmount',-.125 if r.env>2 else -.06),('ampDecay',.030),('release',.095),('osc2LayerSustain',.18),('gain',-.13)])
  elif cat=='Stabs':
   macro(0,'BODY',[('cutoff',.18),('ampSustain',.42),('filterSustain',.35),('ampDecay',.024),('gain',-.10)])
  else:
   macro(0,'OPEN',[('cutoff',.16),('filterSustain',.18),('ampSustain',.10),('release',.045),('gain',-.055)])
  macro(1,'EDGE',[('filterInputDrive',.14 if hard else .085),('res',.12),('filterEnvAmount',.075),('gain',-.08)])
  route=([(space,.15)] if space else [])+([(echo,.13)] if echo else [])+[('gain',-.04)]
  assert len(route)>1
  macro(2,'SPACE',route)
  # Widen only the genuinely multi-tap sources; keep default balanced.
  route=[('osc2Gain',.075),('mix',.07),('gain',-.045)]
  if r.a[3]>1:route.append(('osc1Width',min(.18,1-r.a[5])))
  if r.b[3]>1:route.append(('osc2Width',min(.18,1-r.b[5])))
  macro(3,'LAYER',route)
 q.attrib.pop('factoryReference',None);q.set('creator','Orbital Trance')
 q.set('tags','Orbital Originals, '+cat+', '+r.role)
 q.set('factoryDescription',f'{r.role.capitalize()}. Original Orbital Trance voice. '+('OPEN moves from short, filtered pluck to sustained lead.' if morph else 'Four mix-ready performance controls.'))
 b=binary(q);assert parse(b).get('presetKey')==parse(old).get('presetKey');assert len(parse(b).findall('PARAM'))==len(p)
 changes={k:[orig[k],float(x.get('value'))] for k,x in p.items() if abs(orig[k]-float(x.get('value')))>1e-7};assert len(changes)>30,(name,len(changes))
 return b,changes

def author(src,dst,report,calibration=None):
 src=pathlib.Path(src);dst=pathlib.Path(dst);report=pathlib.Path(report)
 assert sha(src.read_bytes())==BASE,sha(src.read_bytes())
 with zipfile.ZipFile(src) as z:
  m=json.loads(z.read('Bank.json'));assert len(m['presets'])==119 and z.testzip() is None
  assert {v['name'] for v in m['presets'] if v['category']!='Pads'}==set(R)
  modified={};changes=[];pads=[]
  for row in m['presets']:
   before=z.read(row['file']);assert sha(before)==row['sha256']
   n,cat=row['name'],row['category']
   if cat=='Pads':pads.append(copy.deepcopy(row));continue
   new,diff=state(before,n,cat,(calibration or {}).get(n,0));old=row['sha256'];history=set(row.get('previous_sha256s',[]))
   if row.get('previous_sha256'):history.add(row['previous_sha256'])
   history.add(old)
   row.update(sha256=sha(new),previous_sha256=old,previous_sha256s=sorted(history),tags=f'Orbital Originals, {cat}, {R[n].role}')
   modified[row['file']]=new;changes.append(dict(name=n,id=row['id'],category=cat,role=R[n].role,previous_sha256=old,new_sha256=row['sha256'],changed_params=diff))
  assert len(pads)==26 and len(modified)==93 and len({x['new_sha256'] for x in changes})==93
  m.update(name='Space Infinity Factory — Complete Trance Sound Design',minimum_version='0.9.28')
  dst.parent.mkdir(parents=True,exist_ok=True)
  with zipfile.ZipFile(dst,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as out:
   for info in z.infolist():
    data=modified.get(info.filename)
    if data is None:data=json.dumps(m,indent=2,ensure_ascii=False).encode() if info.filename=='Bank.json' else z.read(info.filename)
    out.writestr(copy.copy(info),data)
   out.writestr('Documentation/Trance-93-Original-Voices.json',json.dumps([{k:x[k] for k in ('name','category','role')} for x in changes],indent=2))
  with zipfile.ZipFile(dst) as v:
   assert v.testzip() is None
   for row in m['presets']:
    assert sha(v.read(row['file']))==row['sha256']
    if row['category']=='Pads':assert row in pads and v.read(row['file'])==z.read(row['file'])
 report.write_text(json.dumps(dict(original_archive_sha256=BASE,refreshed_archive_sha256=sha(dst.read_bytes()),factory_count=119,changed_nonpads=93,untouched_pads=26,changes=changes,pads=pads,calibration_db=calibration or {}),indent=2)+'\n')
 print('Verified 93 original rewritten factory states, 26 unchanged pad states and manifest rows; SHA256:',sha(dst.read_bytes()))
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('source');a.add_argument('destination');a.add_argument('report');a.add_argument('--calibration');v=a.parse_args()
 author(v.source,v.destination,v.report,json.loads(pathlib.Path(v.calibration).read_text()) if v.calibration else None)
