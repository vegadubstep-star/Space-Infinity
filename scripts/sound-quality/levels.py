"""Plan conservative static trims from native pre-limiter and reconstructed peaks."""
import argparse,json,math
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('measurements',type=Path);p.add_argument('output',type=Path);a=p.parse_args();rows=json.loads(a.measurements.read_text());plan={};held=[]
for r in rows:
 m=r['metrics'];normal=m['normal'];stress=m['stress'];wanted=-19-normal['lufs']
 if abs(wanted)<=1.5:continue
 worst=max(normal['pre_safety_peak'],stress['pre_safety_peak'],normal['true_peak_4x'],stress['true_peak_4x'])
 room=max(0,20*math.log10(.89/max(1.e-12,worst))-.1)
 delta=max(-3,wanted) if wanted<0 else min(3,wanted,room)
 delta=max(-48,min(24,m['reference_gain_db']+delta))-m['reference_gain_db']
 if abs(delta)<.3:held.append({'key':m['key'],'name':r['name'],'reason':'Preserve transient and macro/chord headroom instead of driving the limiter harder.','wanted_db':wanted,'safe_boost_db':room});continue
 plan[m['key']]={'name':r['name'],'id':r['id'],'old_gain_db':m['reference_gain_db'],'correction_db':round(delta,6),'new_gain_db':round(m['reference_gain_db']+delta,6),'normal_lufs_before':normal['lufs'],'worst_peak_before':worst,'predicted_worst_peak_after':worst*10**(delta/20)}
a.output.write_text(json.dumps(plan,indent=2)+'\n');a.output.with_name('Level-Headroom-Limits.json').write_text(json.dumps(held,indent=2)+'\n');print('Safe outlier corrections:',len(plan),'Headroom holds:',len(held))
