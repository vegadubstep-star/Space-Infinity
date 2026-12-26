"""Generate a typed parameter assignment PLAN, not serialized preset files.
The future native builder must apply these to a fresh new-engine state, add
the real Rack modules through its API and read each value back. Do not mutate
old factory state bytes, or carry old waveform/sample blobs and routes.
"""
from pathlib import Path
import argparse,csv,json,math,sys
p=argparse.ArgumentParser()
p.add_argument('recipes',type=Path);p.add_argument('verified_inputs',type=Path);p.add_argument('result',type=Path)
p.add_argument('--semantic-script-dir',type=Path,required=True)
args=p.parse_args()
sys.path.insert(0,str(args.semantic_script_dir))
from gin_semantic_input_0928 import parse,slots,rack
states=[parse((args.verified_inputs/f'pad-{i}-loaded-state.bin').read_bytes()) for i in range(6)]
registry=[{x.get('id') for x in s if x.tag=='PARAM'} for s in states]
common=set.intersection(*registry)
assert all(len(r)==len(common) for r in registry)
w={'saw':0,'square':1,'sine':2,'triangle':3}
recipes=list(csv.DictReader(args.recipes.open()))
assert len(recipes)==26 and len({r['name'] for r in recipes})==26
# Choice values from actual TimeParams.inc, index0 free, 5 eighth, 6 dotted
# eighth, 8 quarter, 9 dotted quarter. Right timing is a deliberate design,
# not inferred from old state. Distinct roles choose width/diffusion/wet EQ.
def delay(role):
    left=6 if role.startswith('eighth-dotted') else 5 if role.startswith('eighth') else 8
    right=8 if left in (5,6) else 6
    dark=any(x in role for x in ('dark','warm','soft','distance','long'))
    diffuse=any(x in role for x in ('diffuse','shimmer','ensemble','distance','soft'))
    return {'syncL':left,'syncR':right,'pingpong':int('pingpong' in role),'width':125 if 'wide' in role or 'pingpong' in role else 105,
            'lowcut':310 if 'lowcut' in role else 185,'highcut':4400 if dark else 6700 if diffuse else 8800,
            'character':int(diffuse),'diffusion':55 if diffuse else 22}
out=[]
for r in recipes:
    val=lambda k:float(r[k])
    m={'source':0,'engineMode':0,'voiceMode':0,'cleanVCO':1,'manualUnison':1,'modernUnison':1,
       'osc1Enabled':1,'osc2Enabled':1,'osc1UnisonMode':0,'osc2UnisonMode':0,'osc1Stack':0,'osc2Stack':0,
       'wave':w[r['wave_a']],'osc2Wave':w[r['wave_b']]+1,
       'osc1Octave':int(r['oct_a']),'osc2Octave':int(r['oct_b']),'osc1Semitone':0,'osc2Semitone':int(r['semi_b']),
       'osc1Unison':int(r['taps_a']),'osc2Unison':int(r['taps_b']),'osc1Range':val('range_a_ct'),'osc2Range':val('range_b_ct'),
       'osc1Detune':val('detune_a'),'osc2Detune':val('detune_b'),'osc1Width':val('width_a'),'osc2Width':val('width_b'),
       'osc1Gain':val('gain_a_db'),'osc2Gain':val('gain_b_db'),'mix':val('mix'),
       'osc1Warp':0,'osc2Warp':0,'osc1WTSpread':0,'osc2WTSpread':0,'wavetableScan':0,'osc2WTPos':0,
       'filterMode':int(r['filter_mode']),'cutoff':val('cutoff_hz'),'res':val('res'),'filterEnvAmount':val('env_oct'),
       'padEnvelopeRange':1,'ampTimed':1,'ampLong':0,'attack':val('attack_s')/12,'release':val('release_s')/12,
       'ampDecay':val('decay_s'),'ampSustain':val('sustain'),'declickEnabled':1,
       'subEnabled':int(val('sub')>0),'subLevel':val('sub'),'lowWeight':val('weight'),'oscMelt':val('melt'),
       'motionDepth':0,'lfodepth':0,'vibratoEnabled':0,
       'designerLfo3Enabled':0}
    assert 1<=m['osc1Unison']<=8 and 1<=m['osc2Unison']<=8
    assert 0<=m['attack']<=1 and 0<=m['release']<=1 and .005<=m['ampDecay']<=8
    assert 80<=m['cutoff']<=16000 and 0<=m['res']<=.95 and -6<=m['filterEnvAmount']<=6
    route={}
    for i in (1,2):
        x=f'designerLfo{i}'
        m[x+'Enabled']=1;m[x+'Speed']=val(f'lfo{i}_hz');m[x+'Sync']=0
        m[x+'Mode']=0;m[x+'Mono']=1;m[x+'CurveEnabled']=0
        # Authored periodic smooth approximation using native 17-point curve.
        # Values are linear control points, not musical audio.
        for q in range(17):
            point=f'motionPoint{q}' if i==1 else f'{x}Point{q}'
            m[point]=.5+.5*math.sin(2*math.pi*q/16)
        route[f'lfoFlexTarget{i-1}_0']=r[f'lfo{i}_target']
        m[f'lfoFlexDepth{i-1}_0']=val(f'lfo{i}_depth')
        m[f'lfoFlexPolarity{i-1}_0']=1
        assert .01<=m[x+'Speed']<=20 and -1<=m[f'lfoFlexDepth{i-1}_0']<=1
    # Actual new rack slot ordering must be checked from the native API;
    # first add Chorus(type1), Delay(type9), Reverb(type10) in blank rack.
    d=delay(r['delay_role'])
    m.update({'SS_S1_mix':val('chorus_pct'),'SS_S1_mode':2,'SS_S1_bypass':0,
             'SS_S2_fx9p0':0,'SS_S2_fx9p4':d['syncL'],'SS_S2_fx9p5':d['syncR'],'SS_S2_fx9p6':val('feedback_pct'),
             'SS_S2_fx9p7':d['pingpong'],'SS_S2_fx9p10':d['width'],'SS_S2_fx9p11':val('delay_wet_pct'),
             'SS_S2_fx9p18':d['lowcut'],'SS_S2_fx9p19':d['highcut'],'SS_S2_fx9p23':d['character'],'SS_S2_fx9p25':d['diffusion'],
             'SS_S3_fx10p0':0,'SS_S3_fx10p2':2,'SS_S3_fx10p4':val('reverb_s'),'SS_S3_fx10p14':val('reverb_wet_pct')})
    # Reverb roles kept distinct through decay/mix; further size, diffusion and
    # damping tuning requires actual audition rather than asserting quality.
    assert 0<=m['SS_S2_fx9p6']<=94 and .15<=m['SS_S3_fx10p4']<=15
    missing=set(m)-common
    assert not missing,(r['name'],sorted(missing))
    out.append({'display_name':r['name'],'role':r['role'],'new_engine_revision_required':True,
                'legacy_filter_mode':m['filterMode'],'current_optimized_tile_filter_supported':m['filterMode']<=4,
                'rack_types_in_order':[1,9,10],'parameter_values':m,'flexible_target_attributes':route,
                'native_state_created':False})
result={'notice':'Mapping plan only. Original 119 state bytes remain unchanged. No browser, bank, VST, audio or native state approval.',
        'registry_verified_actual_loaded_states':len(registry),'parameter_registry_count':len(common),
        'recipe_count':len(out),'explicit_new_engine_route_not_implemented_in_production':True,
        'filter5_names_requiring_native_proof':[x['display_name'] for x in out if not x['current_optimized_tile_filter_supported']],
        'recipes':out}
args.result.write_text(json.dumps(result,indent=2))
print(f'{len(out)} assignment plans, every parameter ID present in all six actual loaded state registries ({len(common)} IDs); {len(result["filter5_names_requiring_native_proof"])} ZDF recipes require native proof; no states written')
