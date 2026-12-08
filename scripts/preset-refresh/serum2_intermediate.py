"""Express decoded Serum 2 settings in the common reconstruction unit model.

The original CBOR JSON is retained alongside the conversion ledger. Serial
filters, third oscillators and repeated FX are explicitly flagged, never silently
presented as an exact import. Factory selection still requires native rendering.
"""
import copy, math

def plain(node):
    return node.get('plainParams',{}) if isinstance(node.get('plainParams'),dict) else {}

def intermediate(entry,params,menus):
    d=entry['data'];raw=[0 if hi==lo else (default-lo)/(hi-lo) for name,lo,hi,unit,default in params.PARAMS]
    ids={row[0]:i for i,row in enumerate(params.PARAMS)};issues=[];embedded={}
    def n(name,value):raw[ids[name]]=min(1,max(0,float(value)))
    def v(name,value):
        spec=params.PARAMS[ids[name]];n(name,(float(value)-spec[1])/(spec[2]-spec[1]) if spec[2]!=spec[1] else 0)
    settings=dict(mono=False,legato=False,polyphony=16,porta_always=False,porta_scaled=False,noise_one_shot=False,noise_pitch_track=False,filter_keytrack=False,unison_range=[2,2],unison_tuning=['Linear','Linear'],chaos_mono=[False,False],chaos_sh=[False,False],reverb_hall=True,a4_hz=440,oversampling=2,chorus_mono=False,known=True)
    tables=[];macros={}
    for i in range(8):
        macros[(24+i) if i<4 else (100+i)]=plain(d.get('Macro'+str(i),{})).get('kParamValue',0)/100
    for i,letter in enumerate('AB'):
        node=d.get('Oscillator'+str(i),{});p=plain(node);wt=node.get('WTOsc'+str(i),{});w=plain(wt)
        enabled=p.get('kParamEnable',i==0)>.5
        n('Osc '+letter+' On',enabled)
        if enabled and p.get('kParamType','kOsc_WT') not in ('kOsc_WT','kOsc_Wavetable'):
            issues.append(f'UNRESOLVED oscillator {letter} engine {p["kParamType"]}: requires sampler/granular reconstruction')
        for src,dst,default in [('kParamOctave','Octave',0),('kParamPitch','Semi',0),('kParamFine','Fine',0),('kParamUnison','Unison',1),('kParamPan','Pan',0),('kParamDetuneWid','UniBlend',75),('kParamUnisonStereo','Uni LR',100)]:v(letter+' '+dst,p.get(src,default))
        n(letter+' Unison',(p.get('kParamUnison',1)-1)/15)
        routing=plain(d.get('RoutingSlot'+str(i),{}));volume=p.get('kParamVolume',.75)
        bus=max(routing.get('kParamFXBus1Level',0),routing.get('kParamFXBus2Level',0))/100
        if volume<.05 and bus>0:
            volume=bus;issues.append(f'{letter}: source is audible through an FX send; native core uses that send level, with flattened routing')
        n(letter+' Vol',math.sqrt(max(0,volume)))
        n(letter+' UniDet',p.get('kParamDetune',.1));n(letter+' CoarsePit',.5+p.get('kParamCoarsePit',0)/128)
        n(letter+' WTPos',w.get('kParamTablePos',0)/256);n(letter+' RandPhase',w.get('kParamRandomPhase',100)/100);n(letter+' Phase',w.get('kParamInitialPhase',180)/360)
        if isinstance(wt.get('embeddedWTData'),list):embedded[i]=wt['embeddedWTData']
        tables.append(wt.get('relativePathToWT',''))
        warp={'kSync':'Sync','kSyncHalfWindow':'Sync 1/2 Win.','kSyncWindow':'Sync Window','kBendPos':'Bend +','kBendNeg':'Bend -','kBendPosNeg':'Bend +/-','kPWM':'PWM','kASYMPos':'Asym +','kASYMNeg':'Asym -','kASYMPosNeg':'Asym +/-','kFlip':'Flip','kMirror':'Mirror','kFM_OSC':'FM (from B)','kPD_OSC':'FM (from B)','kFM_Sub':'FM (Sub)','kOff':'Off'}.get(w.get('kParamWarpMenu','kOff'))
        if warp is None:issues.append(f'UNSUPPORTED {letter} warp {w.get("kParamWarpMenu")}');warp='Off'
        n('WarpOsc'+letter,menus.WARP_NAMES.index(warp)/23);n(letter+' Warp',w.get('kParamWarp',0))
        if w.get('kParamWarpMenu2','kOff')!='kOff':issues.append(f'UNSUPPORTED {letter} second serial warp {w["kParamWarpMenu2"]}')
        settings['unison_range'][i]=p.get('kParamUnisonRange',2)
        settings['unison_tuning'][i]={'kDetuneSuper':'Super','kDetuneExp':'Exp','kDetuneInv':'Inv','kDetuneRandom':'Random'}.get(p.get('kParamDetuneMode'),'Linear')
        stack=p.get('kParamUnisonStack',0)
        if isinstance(stack,(int,float)):n(letter+' Uni Stack',stack/8)
        elif stack:issues.append(f'{letter}: unison stack enum {stack} needs manual mapping')
    for number in range(3):
        p=plain(d.get('Env'+str(number),{}));label='Env'+str(number+1)
        for src,dst,default in [('kParamAttack','Atk',.0005),('kParamHold','Hold' if number==0 else 'Hld',0),('kParamDecay','Dec',1),('kParamRelease','Rel',.015)]:n(label+' '+dst,(max(0,p.get(src,default))/32)**.2)
        n(label+' Sus',math.sqrt(max(0,p.get('kParamSustain',1))) if number==0 else p.get('kParamSustain',1))
        for src,curve in [('kParamCurve1','A'),('kParamCurve2','D'),('kParamCurve3','R')]:n(curve+' curve'+str(number+1),p.get(src,50 if curve=='A' else 66.6)/100)
    f=plain(d.get('VoiceFilter0',{}));ft=f.get('kParamType','MgL12')
    fm={'MgL6':'MG Low 6','MgL12':'MG Low 12','MgL18':'MG Low 18','MgL24':'MG Low 24','L6':'Low 6','L12':'Low 12','L18':'Low 18','L24':'Low 24','H12':'High 12','H24':'High 24','B12':'Band 12','B24':'Band 24','N12':'Notch 12','N24':'Notch 24','LadderMg':'French LP','LadderXp':'German LP'}
    model=fm.get(ft)
    if model is None:issues.append(f'UNSUPPORTED voice filter type {ft}');model='MG Low 12'
    n('Fil Type',menus.FILTER_NAMES.index(model)/95);n('Filter On',f.get('kParamEnable',0));n('Fil Cutoff',f.get('kParamFreq',.5))
    for src,dst,default in [('kParamReso','Fil Reso',0),('kParamDrive','Fil Driv',0),('kParamVar','Fil Var',0),('kParamWet','Fil Mix',100)]:v(dst,f.get(src,default))
    # The two-bus routing is recorded where its full matrix is not available.
    for letter,slot in [('A',0),('B',1),('S',4),('N',3)]:
        routing=plain(d.get('RoutingSlot'+str(slot),{}));dest=routing.get('kParamRoutingDest','kRoutingDestFilter' if slot==0 else 'kRoutingDestDirect')
        n('Osc'+letter+'>Fil',dest=='kRoutingDestFilter')
        if dest not in ('kRoutingDestFilter','kRoutingDestDirect','kRoutingDestMaster','kRoutingDestNone'):issues.append(f'UNSUPPORTED source routing {letter}: {dest}')
    second=plain(d.get('VoiceFilter1',{}))
    if second.get('kParamEnable',0)>.5:issues.append('UNSUPPORTED second voice filter; first filter retained')
    globalp=plain(d.get('Global0',{}));settings.update(mono=globalp.get('kParamMonoToggle',0)>.5,legato=globalp.get('kParamLegato',0)>.5,polyphony=int(globalp.get('kParamPolyCount',16)))
    n('Mod Wheel',globalp.get('kParamModWheel',0)/100)
    n('PortTime',(max(0,globalp.get('kParamPortamentoTime',0))/8)**.2)
    v('Bend U',globalp.get('kParamBendRangeUp',2));v('Bend D',globalp.get('kParamBendRangeDn',-2))
    sub=plain(d.get('Oscillator4',{}));n('Osc S On',sub.get('kParamEnable',0));n('Sub Osc Level',math.sqrt(max(0,sub.get('kParamVolume',.75))));v('SubOscOctave',sub.get('kParamOctave',0))
    noise=plain(d.get('Oscillator3',{}));n('Osc N On',noise.get('kParamEnable',0));n('Noise Level',math.sqrt(max(0,noise.get('kParamVolume',.25))))
    third=plain(d.get('Oscillator2',{}))
    if third.get('kParamEnable',0)>.5:issues.append('UNSUPPORTED third oscillator: saved engine '+str(third.get('kParamType','wavetable'))+'; core A/B preview only')
    # FX instance IDs are needed to match modulation destinations. Multiple
    # effects of one type remain explicit limitations of the native rack.
    effect_ids={};seen=set();fx_order=[]
    for rack in range(3):
        for i,node in enumerate(d.get('FXRack'+str(rack),{}).get('FX',[])):
            kind=next((k for k in node if k.startswith('FX') and isinstance(node[k],dict)),None)
            if kind is None:continue
            effect_ids[(rack,i)]=kind
            if kind in seen:issues.append(f'UNSUPPORTED repeated serial effect {kind} in rack {rack+1}');continue
            seen.add(kind);p=plain(node[kind]);wet=p.get('kParamWet',{'FXDelay':30,'FXReverb':33,'FXChorus':50,'FXHyperD':50}.get(kind,100))/100
            out_label={'FXDelay':'Delay','FXReverb':'Reverb','FXChorus':'Chorus','FXFlanger':'Flg','FXPhaser':'Phaser','FXDistortion':'Dist','FXComp':'Comp'}.get(kind)
            if out_label and 'kParamLevelOut' in p:n('FX '+out_label+' Level',.5*math.sqrt(max(0,p['kParamLevelOut'])))
            if kind=='FXDelay':
                n('Dly Enable',1);n('Dly_Wet',wet);v('Dly_Feed',p.get('kParamFeedback',40));n('Dly_Mode',p.get('kParamMode',0)/2);n('Dly_Link',p.get('kParamLink',0))
                sync=p.get('kParamBeatSync',1);n('Dly_BPM_Sync',sync)
                for side in 'LR':
                    # S2 stores the physical unsynced time, including when its
                    # knob selects a sync division through the same curve.
                    time=p.get('kParamTime'+side,.016625)
                    n('Dly_Tim'+side,max(0,(time*1000-1)/500)**.25);n('Dly_Off '+side,p.get('kParamOffset'+side,1)-.5)
            elif kind=='FXReverb':
                n('Rev Enable',1);n('Verb Wet',wet);v('VerbSize',p.get('kParamSize',33));v('VerbDecay',p.get('kParamDecay',2.144));v('VerbHiCt',p.get('kParamHiCut',50));v('VerbLoCt',p.get('kParamLoCut',0))
            elif kind=='FXDistortion':
                n('Dist Enable',1);n('Dist_Wet',wet);v('Dist_Drv',p.get('kParamDrive',25))
                modes={'kTube':0,'kSoftClip':1,'kHardClip':2,'kDiode1':3,'kDiode2':4,'kLinFold':5,'kSinFold':6,'kZeroSquare':7,'kDownsample':8,'kAsym':9,'kRectify':10,'kXShaper':11,'kXShaperAsym':12,'kSineShaper':13,'kStompBox':14,'kTapeSat':15}
                mode=p.get('kParamMode','kTube');n('Dist_Mode',modes.get(mode,0)/15);n('Dist_PrePost',p.get('kParamPrePost',0)/2);n('Dist_Freq',p.get('kParamFreq',.5))
                if mode not in modes:issues.append('UNSUPPORTED distortion mode '+mode)
            elif kind in ('FXChorus','FXFlanger','FXPhaser'):
                prefix={'FXChorus':'Cho','FXFlanger':'Flg','FXPhaser':'Phs'}[kind];n(prefix+' Enable',1);n(prefix+'_Wet',wet);n(prefix+'_Rate',(max(0,p.get('kParamRate',.078125))/20)**.25)
                if kind=='FXChorus':n('Cho_Dly',math.sqrt(max(0,p.get('kParamDelay1',5))/20));n('Cho_Dep',math.sqrt(max(0,p.get('kParamDepth',20))/20));n('Cho_Feed',p.get('kParamFeedback',10)/100)
                else:v(prefix+('_Dep' if kind=='FXFlanger' else '_Dpth'),p.get('kParamDepth',50));v(prefix+'_Feed',p.get('kParamFeedback',50))
            elif kind=='FXComp':
                n('Comp Enable',1);n('CmpMBnd',p.get('kParamMultiband',0));n('Cmp_Rat',p.get('kParamRatio1',.75));n('Cmp_Thr',1-p.get('kParamThreshold',.5));n('Cmp_Att',math.sqrt(max(0,p.get('kParamAttack',90))/1000));n('Cmp_Rel',math.sqrt(max(0,p.get('kParamRelease',90))/1000))
            elif kind=='FXEQ':
                n('EQ Enable',1)
                for number,side in [(1,'L'),(2,'H')]:
                    n('EQ Frq'+side,math.log(max(22,p.get('kParamFreq'+str(number),500 if side=='L' else 5000))/22)/math.log(20000/22));v('EQ Vol'+side,p.get('kParamGain'+str(number),0));n('EQ Typ'+side,p.get('kParamType'+str(number),0)/2)
            elif kind=='FXHyperD':n('Hyp Enable',1);n('Hyp_Wet',wet);n('HypDim_Mix',p.get('kParamWetDim',0)/100)
            else:issues.append(f'UNSUPPORTED source effect {kind}; asset retained for manual reconstruction')
            fx_order.append(kind)
    shapes=[]
    for i in range(8):
        node=d.get('LFO'+str(i),{});p=plain(node);curve=node.get('curveData',{})
        shapes.append(dict(xs=curve.get('xVals',[0,.5,1]),ys=curve.get('yVals',[0,1,1]),curves=curve.get('curveVals',[.5,.5]),settings=dict(hz_mode=p.get('kParamBeatSync',1)<.5,dotted=p.get('kParamDotted',0)>.5,triplet=p.get('kParamTriplets',0)>.5,anchor=p.get('kParamAnchored',1)>.5,mode={'Free':'off','Envelope':'env','Trigger':'trig','Retrigger':'trig'}.get(p.get('kParamMode','Retrigger'),'trig'),known=True)))
        if i<4:n(f'LFO{i+1}Rate',(max(0,p.get('kParamRate',6.25))/100)**.25)
        if i<4:n(f'LFO{i+1} smooth',p.get('kParamSmooth',0)/100)
    mods=[]
    target_names={'VoiceFilter':{'kParamFreq':45,'kParamReso':46,'kParamDrive':47},'FXDelay':{'kParamWet':124,'kParamFeedback':132},'FXReverb':{'kParamWet':81},'FXChorus':{'kParamWet':116},'FXDistortion':{'kParamDrive':97,'kParamWet':96},'FXHyperD':{'kParamWet':147}}
    for key,node in d.items():
        if not key.startswith('ModSlot') or not node.get('source'):continue
        p=plain(node);amount=p.get('kParamAmount',0)/100
        if not amount:continue
        kind=node.get('destModuleTypeString');name=node.get('destModuleParamName');osc=node.get('destModuleID',0)
        dest=target_names.get(kind,{}).get(name)
        if kind=='Oscillator' and osc in (0,1):dest={'kParamVolume':1+13*osc,'kParamFine':5+13*osc,'kParamDetune':7+13*osc,'kParamPitch':4+13*osc,'kParamCoarsePit':10+13*osc}.get(name)
        if kind=='Oscillator' and osc==3:dest={'kParamVolume':27}.get(name)
        if kind=='Oscillator' and osc==4:dest={'kParamVolume':33}.get(name)
        if kind=='WTOsc' and osc in (0,1):dest={'kParamWarp':9+13*osc,'kParamTablePos':11+13*osc}.get(name)
        if kind=='Env' and osc<3:dest={'kParamCurve1':71+osc*3,'kParamCurve2':72+osc*3,'kParamCurve3':73+osc*3}.get(name)
        src=node['source'][0];source=(13 if src==16 else src-1 if 6<=src<=13 else src-1 if 25<=src<=28 else src+75 if 29<=src<=32 else src if src<5 else 200+src)
        if dest is None:
            issues.append(f'UNSUPPORTED {key}: source {src} -> {kind} {osc}.{name}');continue
        aux=node['source'][1] if len(node['source'])>1 else 0
        mods.append(dict(slot=int(key[7:])+1,source=source,aux_source=aux,dest=dest,amount=amount,out_range=p.get('kParamOutput',100)/100,bipolar=p.get('kParamBipolar',0)>.5))
    # Preserve every original node in the source JSON, never overwrite it with
    # this intermediate representation. Saved macro resolution is shared.
    return dict(name=entry['meta']['presetName'],author=entry['meta'].get('presetAuthor',''),params=raw,wavetable_a=tables[0],wavetable_b=tables[1],noise_sample=d.get('Oscillator3',{}).get('NoiseOsc3',{}).get('relativePathToNoiseSample',''),mod_slots=mods,lfo_shapes=shapes,settings=settings,fx_order=fx_order,source_file=entry['path'],source_path=entry['source'],_embedded=embedded,_resource_status='Serum 2 embedded or referenced wavetable data',_limitations=issues,_macro_values=macros,_format='Serum 2 CBOR',_clip=d.get('MidiClip0',{}).get('clip',{}))
