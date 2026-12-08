"""Reconstruct decoded owner-supplied patch data, with an explicit loss ledger.

Input JSON comes from offline format inspection, never from preset names. No
third-party decoder is linked into Infinity. Unresolved resources are reported;
such candidates are not eligible for the final bank without a manual review.
"""
from pathlib import Path
import argparse, collections, hashlib, importlib.util, json, math, re, struct, sys, zlib
import numpy as np
from scipy import signal

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'scripts/anthem-bank'))
import build as bank
from performance_routes import author as performance
from inspect_uploads import serum

def canonical(path):
    return str(path).replace('\\','/').strip('/').casefold()

def load_module(path):
    spec=importlib.util.spec_from_file_location(path.stem,path)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    return module

def gain_db(amplitude):
    return max(-60,20*math.log10(max(float(amplitude),.001)))

def category(name):
    n=name.upper()
    if n.startswith(('BS SEQ','BS_SEQ','BASS_SEQ','BASS SEQ')):return 'Arps'
    if n.startswith(('BASS','BS ')):return 'Bass'
    if n.startswith(('PAD','PD_')):return 'Pads'
    if n.startswith(('PLUCK','PL ','PL_')):return 'Plucks'
    if n.startswith(('ARP','SEQ')):return 'Arps'
    if n.startswith(('KEYS','GUITAR')):return 'Instruments'
    if n.startswith('FX'):return 'Stabs'
    return 'Leads'

class Reconstruction:
    def __init__(self,out,lookup):
        self.out=out;self.lookup=lookup;self.issues=[];self.stages={};self.settings={}
        self.routes=[];self.table_report=[]

    def set(self,key,value):
        spec=bank.INVENTORY[key]
        assert math.isfinite(value),(key,value)
        v=min(spec['maximum'],max(spec['minimum'],float(value)))
        if abs(value-v)>1e-5:self.issues.append(f'{key}: {value:.6g} limited to {v:.6g} by native range')
        if spec['type'] in ('choice','boolean','integer'):v=int(round(v))
        self.settings[key]=v
        return v

    def route(self,source,target,depth,bipolar=False):
        if sum(r['source']==source for r in self.routes)>=16:
            self.issues.append(f'{target}: native source assignment slots exhausted');return
        if abs(depth)>1:self.issues.append(f'{target}: modulation excursion exceeds native assignment range')
        self.routes.append(dict(source=source,target=target,depth=min(1,max(-1,depth)),bipolar=bipolar))

    def tuning(self,prefix,total,fine):
        # Carry fine cents through the semitone control instead of losing them.
        carry=math.floor((fine+50)/100);total+=carry;fine-=100*carry
        octave=min(3,max(-3,round(total/12)));semi=total-12*octave
        self.set(prefix+'Octave',octave);self.set(prefix+'Semitone',semi);self.set(prefix+'Tune',fine)

    def table(self,path,embedded=None):
        key=canonical(path);data=embedded
        origin='embedded patch resource'
        if data is None:
            data=self.lookup.get(key);origin='matching supplied embedded wavetable'
        if data is None and not key:
            data=np.linspace(-1,1,2048,endpoint=False);origin='documented initial saw'
        if data is None:
            self.issues.append(f'UNRESOLVED wavetable: {path}; preview uses initial saw, not approved for factory selection')
            data=np.linspace(-1,1,2048,endpoint=False);origin='unresolved preview only'
        data=np.asarray(data,dtype=np.float64)
        assert data.size%2048==0 and data.size>=2048 and np.isfinite(data).all()
        f=data.reshape(-1,2048)
        self.table_report.append(dict(path=path,origin=origin,source_frames=len(f),sha256=hashlib.sha256(data.astype('<f4').tobytes()).hexdigest()))
        # Native tables have 32 frames per source. Preserve endpoint position
        # and linear interpolation, with Fourier resampling of each cycle.
        ix=np.linspace(0,len(f)-1,32);lo=np.floor(ix).astype(int);hi=np.minimum(len(f)-1,lo+1)
        return signal.resample(f[lo]*(1-(ix-lo)[:,None])+f[hi]*(ix-lo)[:,None],512,axis=1)

    def warp(self,table,mode,amount,prefix):
        self.set(prefix+'Warp',0);self.set(prefix+'WarpAmount',0)
        native={'Off':0,'FM (from B)':1,'FM (from A)':1,'PWM':3,'FM (Sub)':4,'Mirror':2}
        if mode in native:
            self.set(prefix+'Warp',native[mode]);self.set(prefix+'WarpAmount',amount)
            if mode!='Off':self.issues.append(f'{prefix}: {mode} uses Infinity transfer curve; compare by ear')
            return table
        # A static source transform is preferable to silently ignoring a warp.
        self.issues.append(f'{prefix}: {mode} baked into table at saved amount; moving warp is not equivalent')
        p=np.arange(512)/512
        if mode.startswith('Sync'):q=(p*(1+15*amount))%1
        elif mode.startswith('Bend'):q=p**(2**((-1 if mode=='Bend -' else 1)*amount*3))
        elif mode.startswith('Asym'):q=(p+amount*.18*np.sin(2*np.pi*p))%1
        elif mode=='Flip':q=np.where(p<.5,p,(p-.5*amount)%1)
        elif mode=='Quantize':return np.round(table*max(2,32*(1-amount)))/max(2,32*(1-amount))
        else:
            self.issues.append(f'UNSUPPORTED {prefix} warp {mode}; needs manual reconstruction')
            return table
        return np.array([np.interp(q,np.r_[p,1],np.r_[r,r[0]]) for r in table])

    def save_tables(self,tables):
        combined=np.concatenate(tables);peak=float(np.max(np.abs(combined)))
        if peak>1:
            combined=combined/peak
            self.stages['table_headroom']=dict(status='common linear attenuation preserves A/B balance',gain=1/peak)
            for prefix in ('osc1','osc2'):
                self.set(prefix+'Gain',self.settings.get(prefix+'Gain',0)+20*math.log10(peak))
        data=combined.astype('<f4').tobytes()
        path=self.out/'tables'/(hashlib.sha256(data).hexdigest()+'.f32')
        path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
        return str(path)

    def finish(self,row,source):
        row.update(settings=self.settings,routes=self.routes,macro_labels=['OPEN','WIDTH','BITE'],sound_quality_revision=1,
                   description='Reconstructed source voice. OPEN changes brightness and reduces ambience; WIDTH adds spread; BITE adds harmonic edge.')
        self.route(0,'cutoff',.45)
        if self.settings.get('delayEnabled'):self.route(0,'echoMix',-.13)
        if self.settings.get('reverbEnabled'):self.route(0,'reverb',-.12)
        self.route(1,'osc1Width',.23);self.route(2,'filterInputDrive',.18)
        performance(row)
        self.stages['performance']=dict(status='authored',labels=row['macro_labels'],routes=len(row['routes']))
        self.stages['native_audio']=dict(status='pending')
        self.stages['loudness_and_headroom']=dict(status='pending')
        self.stages['cross_bank_similarity']=dict(status='pending')
        self.stages['final_selection']=dict(status='pending')
        # Validate the actual payload now, including route IDs and numeric ranges.
        payload=bank.patch(row)
        report=dict(source=source,name=row['name'],category=row['category'],stages=self.stages,tables=self.table_report,
                    limitations=list(dict.fromkeys(self.issues)),payload_sha256=hashlib.sha256(payload).hexdigest(),
                    resource_complete=not any(x.startswith('UNRESOLVED') for x in self.issues),
                    all_routes_supported=not any(x.startswith('UNSUPPORTED') for x in self.issues))
        return row,report

def embedded_fxp(patch):
    """Read only unambiguous appended float tables; never guess audio boundaries."""
    raw=Path(patch['source_file']).read_bytes();decoder=zlib.decompressobj();main=decoder.decompress(raw[60:])
    a,b,noise=struct.unpack_from('<3i',main,0x4208)
    if len(decoder.unused_data)<=4:return {},'no appended resource'
    extra=zlib.decompress(decoder.unused_data)
    if not extra:return {},'empty appended resource'
    flags=[i for i,f in enumerate((a,b)) if f<0]
    if noise<0:return {},'custom noise/sample payload boundaries unresolved'
    if len(flags)==1 and len(extra)%8192==0 and len(extra)<=2048*256*4:
        return {flags[0]:np.frombuffer(extra,dtype='<f4')},'one unambiguous embedded float table'
    if len(flags)==2 and len(extra)==16384:
        return {0:np.frombuffer(extra[:8192],dtype='<f4'),1:np.frombuffer(extra[8192:],dtype='<f4')},'two single-cycle embedded tables'
    return {},'multiple embedded-resource boundaries unresolved'

def convert_serum1(patch,index,out,lookup,params,menus):
    c=Reconstruction(out,lookup);s=c.settings;raw=list(patch['params']);by_name={r[0]:i for i,r in enumerate(params.PARAMS)}
    # A saved patch is the sound at its saved macro positions. Resolve those
    # offsets in the source's own normalised domain BEFORE unit conversion.
    # The three factory performance macros are then authored from this sound.
    baked=[];macro_offsets=collections.defaultdict(float)
    macro_values=dict(patch.get('_macro_values',{24+i:raw[218+i] for i in range(4)}))
    macro_values[1]=raw[217] # Saved mod-wheel position is part of the source sound.
    macro_values[13]=1.0   # Reconstruct the source tone at the stated velocity-127 reference.
    for m in patch['mod_slots']:
        if m['source'] not in macro_values or m['dest']>=len(raw) or m['dest']==273:continue
        if m['source']==13 and m['dest']==45:continue # Native velocity cutoff remains dynamic.
        source=macro_values[m['source']];source=2*source-1 if m['bipolar'] else source
        auxiliary=macro_values.get(m['aux_source'],1)
        value=source*m['amount']*m['out_range']*auxiliary
        macro_offsets[m['dest']]+=value
        baked.append(dict(slot=m['slot'],target=m['dest'],source_position=macro_values[m['source']],offset=value))
    for dest,offset in macro_offsets.items():raw[dest]=min(1,max(0,raw[dest]+offset))
    c.stages['saved_macros']=dict(status='saved macro/wheel positions and velocity-127 source tone resolved before conversion; factory controls reauthored',values=macro_values,applied=baked)
    def n(name):return raw[by_name[name]]
    def v(name):
        p=params.PARAMS[by_name[name]];return p[1]+(p[2]-p[1])*n(name)
    def put(key,value):return c.set(key,value)
    cat=category(patch.get('source_path',patch['name']))
    # Source path is often just a disk path. The internal name is the fallback.
    if cat=='Leads':cat=category(Path(patch['source_file']).name)
    if cat=='Leads':cat=category(patch['name'])
    put('source',0);put('ampLong',0);put('ampVelocity',0);put('filterVelocity',0);put('analogueCharacter',.025);put('labMovement',.015);put('soundLife',.015)
    if any(m['source']==13 and m['dest'] in (1,14,27,33) for m in patch['mod_slots']):
        put('ampVelocity',.65)
        c.issues.append('Source oscillator velocity tone/level reconstructed at velocity 127; native VCA velocity response approximates softer notes')
    emb,resource_status=(patch['_embedded'],patch['_resource_status']) if '_embedded' in patch else embedded_fxp(patch)
    tables=[]
    c.issues.extend(patch.get('_limitations',[]))
    for i,letter in enumerate('AB'):
        prefix='osc'+str(i+1);enabled=n('Osc '+letter+' On')>.5;put(prefix+'Enabled',enabled)
        p=patch['wavetable_'+letter.lower()]
        other_warp=menus.indexed(n('WarpOsc'+('B' if i==0 else 'A')),(23,)) or 0
        needed_as_modulator=other_warp in (18,19,20)
        if not enabled and not needed_as_modulator and i not in emb and canonical(p) not in lookup:p=''
        table=c.table(p,emb.get(i))
        total=round(v(letter+' Octave'))*12+round(v(letter+' Semi'))+round((n(letter+' CoarsePit')-.5)*128)
        c.tuning(prefix,total,v(letter+' Fine'))
        put(prefix+'Gain',gain_db(n(letter+' Vol')**2));put(prefix+'Pan',v(letter+' Pan')/50)
        # FXP stores the sixteen choices as 0/15 .. 15/15: zero is ONE voice.
        put(prefix+'Unison',1+round(15*n(letter+' Unison')))
        if cat=='Pads' and s[prefix+'Unison']>6:
            c.issues.append(prefix+': pad unison limited to six voices for practical polyphony');s[prefix+'Unison']=6
        for key,param in [('Detune','UniDet'),('Blend','UniBlend'),('Width','Uni LR'),('Rand','RandPhase'),('Phase','Phase')]:
            put(prefix+key,n(letter+' '+param))
        source_range=patch['settings']['unison_range'][i]*100
        native_range=min(120,source_range);put(prefix+'Range',native_range)
        put(prefix+'Detune',n(letter+' UniDet')**2*source_range/max(.0001,native_range))
        if enabled and s[prefix+'Unison']>1:c.issues.append(prefix+': saved quadratic detune excursion retained; native voice distribution is an approximation')
        put(prefix+'Stack',menus.indexed(n(letter+' Uni Stack'),(8,)) or 0)
        put(prefix+'UnisonMode',{'Linear':0,'Super':1,'Exp':2,'Inv':3,'Random':4}.get(patch['settings']['unison_tuning'][i],0))
        put(prefix+'WTSpread',abs(v(letter+' Uni WTPos'))/100);put(prefix+'WarpSpread',abs(v(letter+' Uni Warp'))/100)
        wi=menus.indexed(n('WarpOsc'+letter),(23,)) or 0
        table=c.warp(table,menus.WARP_NAMES[wi],n(letter+' Warp'),prefix);tables.append(table)
        put('wavetableScan' if i==0 else 'osc2WTPos',(i*32+n(letter+' WTPos')*31)/63)
        c.stages[prefix]=dict(status='mapped',enabled=enabled,source_transpose=total,source_fine=v(letter+' Fine'),source_warp=menus.WARP_NAMES[wi])
    put('wave',30);put('osc2Wave',31);put('mix',.5 if s['osc2Enabled'] else 0)
    budget=8 if cat in ('Pads','Bass') else 16
    def groups(prefix):
        stack=s.get(prefix+'Stack',0)
        return 1 if stack==0 or stack>=7 else stack+1 if stack<=3 else 1+2*(stack-3)
    before={prefix:s[prefix+'Unison'] for prefix in ('osc1','osc2')}
    for prefix in before:
        if not s[prefix+'Enabled']:
            s[prefix+'Unison']=1;s[prefix+'Stack']=0
            # A silent oscillator can still provide the single FM carrier
            # waveform; its unused unison stack need not consume idle cycles.
    while sum(s[p+'Unison']*groups(p) for p in before if s[p+'Enabled'])>budget:
        adjustable=[p for p in before if s[p+'Enabled'] and s[p+'Unison']>1]
        if not adjustable:break
        prefix=max(adjustable,key=lambda p:s[p+'Unison']*groups(p));s[prefix+'Unison']-=1
    if any(before[p]!=s[p+'Unison'] for p in before):
        c.issues.append(f'Unison reduced for practical polyphony: {before} -> '+str({p:s[p+'Unison'] for p in before}))
    c.stages['voice_budget']=dict(status='bounded unison/stack workload; listening and CPU checks pending',oscillators_per_note=sum(s[p+'Unison']*groups(p) for p in before if s[p+'Enabled']))
    envelope_routes=[m for m in patch['mod_slots'] if m['source'] in (3,4) and m['dest']==45 and abs(m['amount'])>1e-7]
    filter_envelope=max(envelope_routes,key=lambda m:abs(m['amount']))['source']-1 if envelope_routes else 2
    for number,prefix in [(1,'amp'),(filter_envelope,'filter')]:
        for src,dst in [('Atk','attack' if number==1 else 'filterAttack'),('Hold' if number==1 else 'Hld',prefix+'Hold'),('Dec',prefix+'Decay'),('Rel','release' if number==1 else 'filterRelease')]:
            time=32*n(f'Env{number} {src}')**5
            if cat=='Pads' and src=='Rel' and time>.65:
                c.issues.append(f'{prefix} release: {time:.3f}s reduced to 0.65s to avoid excessive pad voice tails');time=.65
            put(dst,time)
        put(prefix+'Sustain',n(f'Env{number} Sus')**2 if number==1 else n(f'Env{number} Sus'))
        for curve,title in [('A','Attack'),('D','Decay'),('R','Release')]:
            # Contour algorithms differ; retain sign/intensity, disclose below.
            put(prefix+title+'Curve',(n(f'{curve} curve{number}')-.5)*2)
    c.stages['envelopes']=dict(status='mapped physical quintic times',contour='native approximation',filter_source_envelope=filter_envelope,source_amp_seconds=[32*n('Env1 '+x)**5 for x in ['Atk','Hold','Dec','Rel']])
    c.issues.append('Envelope contour transfer and anti-click minima use Infinity algorithms')
    fi=menus.indexed(n('Fil Type'),(95,89,88));ft=menus.FILTER_NAMES[fi] if fi is not None else 'unknown'
    put('filterMode',2 if ft.startswith('High') else 3 if ft.startswith('Band') else 4 if '24' in ft else 0)
    character=1 if ft.startswith('Notch') else 5 if ft.startswith('Formant') else 6 if ft.startswith(('Cmb','Combs')) else 2 if ft.startswith('Allpass') else 0
    put('characterFilterMode',character)
    if ft.startswith(('German','French')):put('filterMode',5)
    put('cutoff',8*(22050/8)**n('Fil Cutoff'));put('res',n('Fil Reso'));put('filterInputDrive',n('Fil Driv'));put('filterMorph',n('Fil Var'))
    for letter,key in [('A','routeA'),('B','routeB'),('S','routeSub'),('N','routeNoise')]:put(key,n('Osc'+letter+'>Fil')>.5 and n('Filter On')>.5)
    c.stages['filter']=dict(status='closest native model',source_model=ft,source_mix=n('Fil Mix'))
    c.issues.append('Source filter response is approximated by the closest native model; not an identical model')
    put('voiceMode',2 if patch['settings']['legato'] else 1 if patch['settings']['mono'] else 0)
    put('glideTime',8*n('PortTime')**5);put('pitchUpLimit',abs(v('Bend U')));put('pitchDownLimit',abs(v('Bend D')))
    put('subEnabled',n('Osc S On')>.5);put('subLevel',n('Sub Osc Level')**2 if n('Osc S On')>.5 else 0)
    put('subOctave',round(v('SubOscOctave')));put('subPan',v('Sub Osc Pan')/50)
    put('subWave',[0,1,2,3,4][menus.indexed(n('SubOscShape'),(4,)) or 0])
    noise_on=n('Osc N On')>.5
    if noise_on:
        noise=patch['noise_sample'].casefold()
        if any(x in noise for x in ['white','pink','brightwhite','ac hum','alpha','sid noise']):
            put('noiseLevel',n('Noise Level')**2);put('noiseType',1 if 'pink' in noise else 0)
            put('noiseMode',2 if n('Noise RandPhase')<1e-6 else 0)
            c.issues.append('Noise source uses native noise colour; recording is not present')
        else:c.issues.append('UNRESOLVED noise/sample: '+patch['noise_sample'])
    c.stages['resources']=dict(status=resource_status,noise_enabled=noise_on)
    # Native LFO timing, editable points and polarity are written, not flattened.
    active_lfos={m['source']-5 for m in patch['mod_slots'] if 5<=m['source']<=12 and m['dest']!=273 and abs(m['amount'])>1e-7}
    for i in sorted(active_lfos):
        if i>=3:c.issues.append(f'UNSUPPORTED LFO {i+1}: Infinity has three independent LFOs');continue
        lfo=patch['lfo_shapes'][i];lp='designerLfo'+str(i+1);ls=lfo['settings']
        put(lp+'Enabled',1);put(lp+'CurveEnabled',1);put(lp+'Mode',{'off':0,'trig':1,'env':2,'retrigger':1,'envelope':2}.get(ls['mode'],0))
        put(lp+'Sync',not ls['hz_mode']);put(lp+'Dotted',ls['dotted']);put(lp+'Triplet',ls['triplet']);put(lp+'Host',ls['anchor'])
        smooth=n(f'LFO{i+1} smooth');put(lp+'Smooth',500*smooth**6)
        put(lp+'Rise',4*n(f'LFO{i+1} Rise'));put(lp+'Delay',4*n(f'LFO{i+1} Delay'))
        rate=n(f'LFO{i+1}Rate')
        if ls['hz_mode']:put(lp+'Speed',100*rate**4)
        else:
            div=menus.lfo_division(round(rate*228));bars={'32 bar':32,'16 bar':16,'8 bar':8,'4 bar':4,'2 bar':2,'bar':1,'1/2':.5,'1/4':.25,'1/8':.125,'1/16':.0625,'1/32':.03125,'1/64':.015625,'1/128':.0078125,'1/256':.00390625,'fast':.001953125}[div]
            choices=[1,2,4,8,.5,.25,.125,.0625];j=min(range(8),key=lambda j:abs(math.log2(bars/choices[j])))
            put('motionBars' if i==0 else lp+'Bars',j)
            if choices[j]!=bars:c.issues.append(f'LFO{i+1}: {div} exceeds native clock choices')
        count=min(33,len(lfo['xs']));put(lp+'CurveCount',max(2,count))
        if len(lfo['xs'])>33:c.issues.append(f'LFO{i+1}: source has {len(lfo["xs"])} points; resampled to thirty-three editable points')
        inds=np.linspace(0,len(lfo['xs'])-1,count).round().astype(int)
        for j,k in enumerate(inds):
            put(lp+'X'+str(j),lfo['xs'][k]);put(lp+'Y'+str(j),1-lfo['ys'][k])
            if k<len(lfo['curves']):put(lp+'Bend'+str(j),(lfo['curves'][k]-.5)*2)
    c.stages['lfos']=dict(status='mapped',used_source_lfos=sorted(active_lfos))
    # Map each non-empty matrix row and record every unavailable assignment.
    target={1:'osc1Gain',2:'osc1Pan',5:'osc1Tune',7:'osc1Detune',8:'osc1Blend',9:'osc1WarpAmount',11:'wavetableScan',14:'osc2Gain',15:'osc2Pan',18:'osc2Tune',20:'osc2Detune',21:'osc2Blend',22:'osc2WarpAmount',24:'osc2WTPos',27:'noiseLevel',33:'subLevel',37:'ampDecay',38:'ampSustain',39:'release',45:'cutoff',46:'res',47:'filterInputDrive',53:'filterDecay',81:'reverb',97:'distDrive',103:'flanger',109:'phaser',116:'chorus',124:'echoMix',132:'delayFeedback',143:'eq6Frequency',144:'eq6Q'}
    ledger=[];put('filterEnvAmount',0);envelope_lfos={};spare_lfos=[i for i in range(3) if i not in active_lfos]
    def envelope_source(number):
        if number in envelope_lfos:return envelope_lfos[number]
        if not spare_lfos:return None
        index=spare_lfos.pop();envelope_lfos[number]=index+3;lp='designerLfo'+str(index+1)
        a=32*n(f'Env{number} Atk')**5;h=32*n(f'Env{number} Hld')**5;d=32*n(f'Env{number} Dec')**5;duration=max(.000001,a+h+d)
        put(lp+'Enabled',1);put(lp+'CurveEnabled',1);put(lp+'Mode',2);put(lp+'Sync',0);put(lp+'Speed',1/duration);put(lp+'CurveCount',4)
        for j,(x,y,bend) in enumerate([(0,0,(n(f'A curve{number}')-.5)*2),(a/duration,1,0),((a+h)/duration,1,(n(f'D curve{number}')-.5)*2),(1,n(f'Env{number} Sus'),0)]):
            put(lp+'X'+str(j),x);put(lp+'Y'+str(j),y);put(lp+'Bend'+str(j),bend)
        c.issues.append(f'Env {number}: additional destinations use an editable one-shot LFO with saved attack/hold/decay/sustain; note-off release differs')
        return index+3
    def scan_depth(dest,depth,bipolar):
        start=0 if dest==11 else 32/63;end=31/63 if dest==11 else 1
        base=s['wavetableScan' if dest==11 else 'osc2WTPos'];depth*=31/63
        available=min(base-start,end-base) if bipolar else end-base if depth>=0 else base-start
        if abs(depth)>available+1e-7:
            c.issues.append(f'Parameter {dest}: scan excursion limited to its own source table half to prevent cross-source frames')
            depth=math.copysign(max(0,available),depth)
        return depth
    for m in patch['mod_slots']:
        if m['dest']==273 or not m['source'] or abs(m['amount'])<1e-7:continue
        src=m['source'];dest=m['dest'];amount=m['amount']*m['out_range'];status='unsupported';key=target.get(dest)
        if src in macro_values and not (src==13 and dest==45):
            ledger.append(dict(source_slot=m,status='saved macro value baked in source domain',native_target=key));continue
        if src==filter_envelope+1 and dest==45:
            put('filterEnvAmount',s.get('filterEnvAmount',0)+amount*math.log2(22050/8));status='native filter envelope'
        elif src==filter_envelope+1 and dest in (9,22):
            prefix='osc1' if dest==9 else 'osc2'
            if s.get(prefix+'Warp',0):
                put(prefix+'WarpEnvelope',2);put(prefix+'WarpAmount',max(s[prefix+'WarpAmount'],abs(amount)));status='native filter envelope warp'
        elif src==13 and dest==45:
            excursion=amount*math.log2(22050/8)
            put('cutoff',s['cutoff']*2**(excursion/2));put('filterVelocity',s.get('filterVelocity',0)+excursion);status='native velocity cutoff, centre compensated'
        elif key and src in (3,4):
            native=envelope_source(src-1)
            if native is not None:
                if dest in (11,24):amount=scan_depth(dest,amount,m['bipolar'])
                if dest==45:amount*=math.log2(22050/8)/2
                c.route(native,key,amount,m['bipolar']);status='saved envelope represented by editable one-shot LFO; release differs'
        elif key and (5<=src<=7 or src==2):
            native=src-2 if src>=5 else 9
            if dest in (11,24):amount=scan_depth(dest,amount,m['bipolar'])
            if dest==45:amount*=math.log2(22050/8)/2
            c.route(native,key,amount,m['bipolar']);status='native assignment with native response curve'
        if m['aux_source']:c.issues.append(f'Matrix slot {m["slot"]}: auxiliary source {m["aux_source"]} is not reproduced')
        if status=='unsupported':c.issues.append(f'UNSUPPORTED matrix slot {m["slot"]}: source {src} -> parameter {dest}')
        ledger.append(dict(source_slot=m,status=status,native_target=key))
    c.stages['modulation']=dict(status='reviewed each active slot',slots=ledger)
    # Saved effects use physical timing/feedback; all algorithm substitutions
    # are disclosed. Wet output is measured later, not guessed from these values.
    for enabled,key in [('Rev Enable','reverbEnabled'),('Dly Enable','delayEnabled'),('Cho Enable','chorusEnabled'),('Flg Enable','flangerEnabled'),('Phs Enable','phaserEnabled'),('Dist Enable','distEnabled'),('Comp Enable','compEnabled'),('EQ Enable','eqEnabled')]:put(key,n(enabled)>.5)
    put('reverb',n('Verb Wet'));put('reverbSize',n('VerbSize'));put('reverbDamping',n('VerbHiCt'));put('reverbWetLowGain',-18*n('VerbLoCt'))
    put('echoMix',n('Dly_Wet'));put('echoMode',1+(menus.indexed(n('Dly_Mode'),(2,)) or 0));put('echoLink',n('Dly_Link')>.5);put('delayFeedback',n('Dly_Feed'))
    for side in 'LR':
        if n('Dly_BPM_Sync')>.5:
            div=menus.delay_division(round(n('Dly_Tim'+side)*228));native={'1/64':1,'1/32':2,'1/16':3,'1/8':4,'1/4':5,'1/2':6,'bar':7,'1 bar':7}
            put('echoSync'+side,native.get(div,5))
            if div not in native:c.issues.append(f'Delay {side}: {div} approximated by native quarter note')
        else:put('echoSync'+side,0);put('echoTime'+side,(1+500*n('Dly_Tim'+side)**4)/1000)
        put('echoOffset'+side,.5+n('Dly_Off '+side))
    put('echoFrequency',40*(18000/40)**n('Dly_Freq'));put('echoBandwidth',n('Dly_BW'))
    put('chorusEngine',0);put('chorus',n('Cho_Wet'));put('chorusRate',20*n('Cho_Rate')**4);put('chorusDepth',n('Cho_Dep')**2);put('chorusDelay',20*n('Cho_Dly')**2);put('chorusFeedback',n('Cho_Feed')*.9)
    for prefix,source in [('flanger','Flg'),('phaser','Phs')]:
        put(prefix,n(source+'_Wet'));put(prefix+'Rate',20*n(source+'_Rate')**4);put(prefix+'Depth',n(source+'_Dep' if source=='Flg' else source+'_Dpth'));put(prefix+'Feedback',n(source+'_Feed')*2-1)
    put('flangerMode',1);put('flangerStereo',v('Flg_Stereo'));put('phaserFrequency',20*900**n('Phs_Frq'))
    di=menus.indexed(n('Dist_Mode'),(15,12)) or 0
    put('distType',[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,17][di]);put('distDrive',n('Dist_Drv'));put('distHot',0);put('distMix',n('Dist_Wet'))
    put('distFilterPosition',menus.indexed(n('Dist_PrePost'),(2,)) or 0);put('distFrequency',8*(13290/8)**n('Dist_Freq'));put('distFilterMorph',n('Dist_L/B/H'));put('distQ',.2+9.8*n('Dist_BW'))
    put('compMode',2 if n('CmpMBnd')>.5 else 1);put('compThreshold',60*math.log10(max(.001,1-n('Cmp_Thr'))));put('compRatio',1/max(.001,1-n('Cmp_Rat')));put('compAttack',max(.1,1000*n('Cmp_Att')**2));put('compRelease',max(.1,1000*n('Cmp_Rel')**2));put('compGain',n('CmpGain')*30)
    if n('Hyp Enable')>.5:
        c.issues.append('Hyper/Dimension ensemble interpreted with native Dimension chorus')
        if not s['chorusEnabled']:put('chorusEnabled',1);put('chorusEngine',1);put('chorus',max(n('Hyp_Wet')*.5,n('HypDim_Mix')))
    if n('FX Fil Enable')>.5:
        index=menus.indexed(n('FX Fil Type'),(95,89,88));name=menus.FILTER_NAMES[index] if index is not None else 'unknown'
        if name.startswith(('MG Low','Low','High','Notch')) and n('FX Fil Wet')>.99:
            put('eqEnabled',1);put('eqMode6',4 if name.startswith('High') else 5 if name.startswith('Notch') else 3);put('eq6Frequency',8*(22050/8)**n('FX Fil Freq'));put('eq6Q',.707+8*n('FX Fil Reso'))
            c.issues.append(f'Serial FX filter {name} represented by a native EQ filter; stage order, slope and saturation differ')
        else:c.issues.append(f'UNSUPPORTED separate serial FX filter {name} with mix {n("FX Fil Wet"):.3f}; source retained in ledger')
    if s['eqEnabled']:
        for i,side in enumerate('LH'):
            put(f'eq{i}Frequency',20*1000**n('EQ Frq'+side));put(f'eq{i}Gain',v('EQ Vol'+side));put(f'eq{i}Q',.3+3.7*n('EQ Q '+side))
            typ=menus.indexed(n('EQ Typ'+side),(2,)) or 0
            put('eqMode'+str(i),0 if typ==1 else (1 if side=='L' else 2) if typ==0 else (4 if side=='L' else 3))
    for label,stage in [('Dist',8),('Flg',5),('Phaser',6),('Chorus',4),('Delay',1),('Comp',0),('Reverb',7)]:
        normal=n('FX '+label+' Level')
        put('fxOutput'+str(stage),40*math.log10(max(.001,2*normal)))
    c.stages['effects']=dict(status='native algorithm interpretations',source_order=patch['fx_order'],source_enabled=[k for k in ['Rev Enable','Dly Enable','Cho Enable','Flg Enable','Phs Enable','Dist Enable','Comp Enable','EQ Enable'] if n(k)>.5])
    c.issues.append('FX timing and wet/drive settings retained; native reverb/chorus/distortion/compressor transfer curves differ')
    row=dict(name=f'Archive {index:03d} '+re.sub(r'^(LEAD|PLUCK|BASS|PAD|KEYS|GUITAR|ARP|FX)\s*[-_ ]*','',patch['name'],flags=re.I)[:42],category=cat,tags=f'{cat}, Source Reconstruction',wavetable_file=c.save_tables(tables),creator='Orbital Trance')
    native_stages={'hyper':4,'distortion':8,'flanger':5,'phaser':6,'chorus':4,'delay':1,'compressor':0,'reverb':7,
                   'FXHyperD':4,'FXDistortion':8,'FXFlanger':5,'FXPhaser':6,'FXChorus':4,'FXDelay':1,'FXComp':0,'FXReverb':7}
    order=patch['fx_order']
    if not order or isinstance(order[0],(int,float)):
        names=['hyper','distortion','flanger','phaser','chorus','delay','compressor','reverb','eq','filter']
        order=[name for _,name in sorted(zip(order,names))] if len(order)==10 else names
    translated=[]
    for name in order:
        if name in native_stages and native_stages[name] not in translated:translated.append(native_stages[name])
    row['fx_order']=translated+[i for i in range(9) if i not in translated]
    c.stages['effects']['native_stage_order']=row['fx_order']
    if cat=='Arps' and patch.get('_clip',{}).get('notes'):
        notes=sorted(patch['_clip']['notes'],key=lambda n:(n['timeStamp'],-n['noteNum']))
        end=max(n['timeStamp']+n['length'] for n in notes)
        step=.25 if end<=4.001 else .5 if end<=8.001 else 1
        put('tranceArpEnabled',1);put('tranceArpCustom',1);put('tranceArpClock',1);put('tranceArpNoteMode',0);put('patternRate',{.25:2,.5:1,1:0}[step]);put('sequenceLength',16);put('patternGate',.8);put('arpOctaves',1)
        root=notes[0]['noteNum'];gates=[];selected=[]
        for i in range(16):
            cell=[note for note in notes if int(math.floor(note['timeStamp']/step+1e-5))==i]
            note=cell[0] if cell else None
            put('stepOn'+str(i),bool(note));put('stepPitch'+str(i),note['noteNum']-root if note else 0);put('stepVelocity'+str(i),note.get('attributes',[1])[0] if note else 1)
            gates.append(min(32,max(.01,note['length']/step)) if note else .8)
            if note:selected.append(dict(step=i,note=note['noteNum'],length=note['length'],source_time=note['timeStamp']))
            if len(cell)>1:c.issues.append(f'Arp step {i+1}: polyphonic/overlapping attacks reduced to one editable note')
        if end>16*step:c.issues.append('Arp phrase exceeds sixteen editable steps; first phrase retained')
        row['arp_note_gates']=gates;c.stages['arp']=dict(status='relative editable phrase',root_note=root,step_beats=step,source_notes=len(notes),mapped=selected)
    elif cat=='Arps':
        c.stages['arp']=dict(status='source LFO/arp automation requires manual phrase reconstruction')
        c.issues.append('UNSUPPORTED arp pitch pattern: no editable MIDI clip was supplied in the decoded source')
    source=dict(name=patch['name'],file=patch['source_file'],archive_entry=patch.get('source_path',''),author=patch['author'],sha256=hashlib.sha256(Path(patch['source_file']).read_bytes()).hexdigest(),format=patch.get('_format','Serum 1 FXP'))
    return c.finish(row,source)

def main():
    p=argparse.ArgumentParser();p.add_argument('--decoded',type=Path,required=True);p.add_argument('--reference',type=Path,required=True);p.add_argument('--owner-manifest',type=Path,required=True);p.add_argument('--serum-pack',type=Path);p.add_argument('--serum2',action='store_true');p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True);lookup={}
    for entry in json.loads(a.owner_manifest.read_text()):
        _,data=serum(entry['result']['path'])
        for key,node in data.items():
            if not key.startswith('Oscillator'):continue
            for key,wt in node.items():
                if key.startswith('WTOsc') and isinstance(wt,dict) and wt.get('embeddedWTData') and wt.get('relativePathToWT'):
                    lookup.setdefault(canonical(wt['relativePathToWT']),wt['embeddedWTData'])
    params=load_module(a.reference/'serum_params.py');menus=load_module(a.reference/'serum_tables.py')
    if a.serum_pack:
        import io,zipfile,warnings
        from scipy.io import wavfile
        with zipfile.ZipFile(a.serum_pack) as z:
            for name in z.namelist():
                if not name.startswith('Tables/') or not name.endswith('.wav'):continue
                with warnings.catch_warnings():
                    warnings.simplefilter('ignore');sr,data=wavfile.read(io.BytesIO(z.read(name)))
                if np.issubdtype(data.dtype,np.integer):data=data.astype(float)/(2**(8*data.dtype.itemsize-1))
                if data.ndim==2:data=data.mean(axis=1)
                if len(data)<2048:data=signal.resample(data,2048)
                assert len(data)%2048==0,name
                lookup[canonical(name.removeprefix('Tables/'))]=data
    rows=[];reports=[]
    for i,patch in enumerate(json.loads(a.decoded.read_text()),1):
        if a.serum2:
            from serum2_intermediate import intermediate
            patch=intermediate(patch,params,menus)
        row,report=convert_serum1(patch,i,a.out,lookup,params,menus);rows.append(row);reports.append(report)
    (a.out/'Recipes.json').write_text(json.dumps(rows,indent=2)+'\n');(a.out/'CONVERSION_LEDGER_PRIVATE.json').write_text(json.dumps(reports,indent=2)+'\n')
    bank.build(rows,a.out/'Candidates.zip',bank_id='reconstruction0913',bank_name='INFINITY Reconstruction Review')
    print(json.dumps(dict(reconstructed=len(rows),resource_complete=sum(r['resource_complete'] for r in reports),categories=dict(collections.Counter(r['category'] for r in rows)),pending='native audio, calibration, similarity and final selection'),indent=2))

if __name__=='__main__':main()
