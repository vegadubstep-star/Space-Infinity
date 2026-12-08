"""Calibrate post-FX reference gain from every checked macro/chord scene.

Final byte-changed states must be rendered again after this step. The tool
never calls predicted headroom a final native audio validation.
"""
from pathlib import Path
import argparse,copy,hashlib,json,sys,math
from reconstruct_uploads import ROOT
sys.path.insert(0,str(ROOT/'scripts/anthem-bank'))
import build as bank
import review

def main():
 p=argparse.ArgumentParser();p.add_argument('selection',type=Path);p.add_argument('checks',type=Path);p.add_argument('output',type=Path);a=p.parse_args();status=json.loads((a.checks/'MERGE_STATUS.json').read_text());assert status['complete'],'Full exact-payload native checks are required before calibration'
 assert status['final_bank_sha256']==hashlib.sha256((a.selection/'Candidates.zip').read_bytes()).hexdigest(),'Checks belong to another bank'
 rows=json.loads((a.selection/'Recipes.json').read_text());maxima={r['id']:r for r in json.loads((a.checks/'collection-max.json').read_text())};controls={r['id']:r for r in json.loads((a.checks/'collection-controls-max.json').read_text())};pads={r['id']:r for r in json.loads((a.checks/'collection-performance.json').read_text())};combined={}
 for i,row in enumerate(rows,1):
  maximum=copy.deepcopy(maxima[i]);control=controls[i];assert maximum['passed'] and control['passed'],(i,maximum['failures'],control['failures'])
  assert maximum['metrics']['native_input_sha256']==control['metrics']['native_input_sha256']
  maximum['metrics']['control_baseline']=control['metrics']['normal']
  if i in pads:
   assert pads[i]['passed'] and pads[i]['metrics']['native_input_sha256']==maximum['metrics']['native_input_sha256']
   maximum['metrics']['pad_overlap']=pads[i]['metrics']
  for knob in ('freeMacro0','freeMacro1','freeMacro2','macro0','macro1','macro2'):
   scene=control['metrics'][knob];assert scene['audible_change'],(i,knob);maximum['metrics']['control_'+knob]=scene
  maximum['metrics']['level_macro_tested']=True;combined[i]=maximum
 report=review.review(rows,combined,peak_priority=True,clean_peak_db=-.8);calibrated=copy.deepcopy(rows);limits=[]
 for i,(before,after,measured) in enumerate(zip(rows,calibrated,report['presets']),1):
  # The customer may already use Trim in OPEN/ENERGY assignments. Changing
  # its baseline can change clamp points and destroy the macro's response.
  # Reference gain and master are unassigned in this bank and stay linear.
  assert not any(r['target'] in ('gain','presetReferenceGain') for r in before['routes'])
  wanted=before['settings'].get('presetReferenceGain',0)+measured['reference_gain_delta_db'];reference=min(24,max(-48,wanted));extra=wanted-reference;old_master=before['settings'].get('gain',bank.BASE['gain']);master=min(1.2,old_master*10**(extra/20))
  after['settings']['presetReferenceGain']=round(reference,6);after['settings']['gain']=round(master,8)
  remaining=extra-20*math.log10(max(1e-12,master)/max(1e-12,old_master))
  if remaining>1e-6:
   trim=before['settings'].get('presetTrim',0);positive=negative=0.
   trim_spec=bank.INVENTORY['presetTrim'];trim_min=trim_spec['minimum'];trim_max=trim_spec['maximum'];trim_span=trim_max-trim_min
   for route in before['routes']:
    if route['target']!='presetTrim':continue
    depth=route['depth']*trim_span
    if route.get('bipolar',False):positive+=abs(depth);negative-=abs(depth)
    else:positive+=max(0,depth);negative+=min(0,depth)
   # Use extra Trim only if every source combination remains inside its
   # unclamped range both before and after. Otherwise keep the macro intact.
   if trim+negative>=trim_min-1e-6 and trim+positive<=trim_max+1e-6:
    addition=min(remaining,max(0,trim_max-trim-positive));after['settings']['presetTrim']=round(trim+addition,6);remaining-=addition
   if remaining>1e-5:limits.append(dict(id=i,name=before['name'],unfilled_gain_db=remaining,reason='Available static gain reached; preserve assigned Trim response instead of changing its clamp points'))
 report['static_gain_limits']=limits
 for before,after in zip(rows,calibrated):
  old=copy.deepcopy(before);new=copy.deepcopy(after)
  for key in ('presetReferenceGain','gain','presetTrim'):old['settings'].pop(key,None);new['settings'].pop(key,None)
  assert old==new,'Calibration changed something other than post-FX gain'
 a.output.mkdir(exist_ok=True);(a.output/'Recipes.json').write_text(json.dumps(calibrated,indent=2)+'\n');(a.output/'ORIGINS_PRIVATE.json').write_bytes((a.selection/'ORIGINS_PRIVATE.json').read_bytes());(a.output/'PRE_CALIBRATION_REVIEW.json').write_text(json.dumps(report,indent=2)+'\n')
 bank.build(calibrated,a.output/'Candidates.zip',factory_resources=True)
 (a.output/'STATUS.json').write_text(json.dumps(dict(status='Post-FX gain calibrated; final native re-render required',presets=len(rows),previous_bank_sha256=status['final_bank_sha256'],calibrated_bank_sha256=hashlib.sha256((a.output/'Candidates.zip').read_bytes()).hexdigest(),clean_peak_target_db=-.8,reason='Native safety detector begins at 0.92; this target remains below its onset. Measured loudness varies with crest factor; no exact equal-LUFS claim.'),indent=2)+'\n')
 print('Calibrated',len(rows),'voices against normal, all-macro/chord and individual control scenes; final re-render still required')
if __name__=='__main__':main()
