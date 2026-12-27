# Public-safe fixture: arbitrary diagnostic waveforms, not commercial presets.
import xml.etree.ElementTree as E,struct,zlib,hashlib,json,zipfile,sys
def frame(r):
 x=b'<?xml version="1.0" encoding="UTF-8"?> '+E.tostring(r,encoding='utf-8')
 return b'VC2!'+struct.pack('<I',len(x))+x+b'\0'
def j64(b):
 a='.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+';v=bits=0;s=[]
 for n in b:
  v|=n<<bits;bits+=8
  while bits>=6:s.append(a[v&63]);v>>=6;bits-=6
 if bits:s.append(a[v&63])
 return str(len(b))+'.'+''.join(s)
def add(r,p):
 for k,v in p.items():E.SubElement(r,'PARAM',id=k,value=str(v))
with zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_DEFLATED) as z:
 rows=[]
 for i in range(2):
  key='QA'+str(i);n='Diagnostic Sparse '+str(i)
  r=E.Element('PARAMETERS',presetDisplayName=n,presetKey='test_'+key,tags='Generic test fixture',circuitVoicingRevision='1',expressionRevision='1',signalFlowRevision='1',soundQualityRevision='1',presetFxPresence='0',freeMacroTarget0_0='cutoff',macroLabel0='CUTOFF')
  p=dict(wave=i,cutoff=1900,res=.1,source=0,osc1Enabled=1,osc2Enabled=0,modernUnison=1,manualUnison=1,osc1Unison=2,osc1Detune=.1,osc1Range=30,osc1Width=.3,osc1Gain=-8,osc2Gain=-60,gain=.45,presetTrim=0,presetReferenceGain=0,attack=.01,ampDecay=.2,ampSustain=.7,release=.1,declickEnabled=1,outputSafety=1,filterMode=1,freeMacro0=0,freeMacroDepth0_0=.15,lfodepth=0,motionDepth=0,filterEnvAmount=0,delayEnabled=0,chorusEnabled=0,reverbEnabled=0,phaserEnabled=0,flangerEnabled=0,compEnabled=0,distEnabled=0,eqEnabled=0,gateEnabled=0,pumpEnabled=0,convolverEnabled=0)
  if i:
   rack=E.Element('SpaceStack',schema='3',quality='0',qualityLock='0',bank='0');c=E.SubElement(rack,'Chain');E.SubElement(c,'Slot',uid='generic-test-delay',id='0',type='9')
   rp={'Input':0,'Output':0,'Wet':100,'S1_fx9p4':8,'S1_fx9p5':5,'S1_fx9p7':1,'S1_fx9p6':15,'S1_fx9p11':10,'S1_fx9p18':250,'S1_fx9p19':6500};add(rack,rp);p.update({'SS_'+k:v for k,v in rp.items()});r.set('spaceStackRack',j64(zlib.compress(frame(rack),6)))
  add(r,p);b=frame(r);path='Presets/'+key+'.sipreset';z.writestr(path,b);rows.append(dict(id=key,file=path,category='Lead',sha256=hashlib.sha256(b).hexdigest()))
 z.writestr('Bank.json',json.dumps(dict(format='SPACE_INFINITY_BANK_V2',id='QA_generic',name='Generic test',minimum_version='0.9.28',presets=rows)))
