"""Join verified C14b production and sampled-region profile data. Amdahl
sensitivity is illustrative, not measured prediction; profiles instrumented
and stage shares not complete callback shares."""
import json,csv,sys
from pathlib import Path
base=Path(sys.argv[1])
production=json.loads((base/'comparison.json').read_text())['rows']
stage=json.loads((base/'profile/profile-summary.json').read_text())['profiles']
out=[]
for p in stage:
 key=tuple(map(int,(p['rate'],p['block'],p['taps'],p['notes'],p['scenario'],p['wave'])))
 matched=[r for r in production if tuple(int(r[k]) for k in ('rate','block','voices','notes','scenario','wave'))==key and float(r['detune'])==.75]
 if len(matched)!=1:continue
 r=matched[0]; stages={s['stage']:s['sampled_share_percent']/100 for s in p['stages']}
 osc=sum(stages.get(x,0) for x in ('oscillator_A','oscillator_B'))
 shared=sum(stages.get(x,0) for x in ('vca_colour','envelope_pitch','synth_preparation','mixer_noise','filter_control','filter_dsp','voice_modulation','voice_dispatch'))
 deadline=r['deadline_ms'];p99=r['after_p99_ms'];p999=r['after_p999_ms']
 need=max(0,1-deadline/p99)
 need_half=max(0,1-.5*deadline/p999)
 out.append(dict(rate=key[0],buffer=key[1],taps=key[2],notes=key[3],scenario=key[4],wave=key[5],
    peak_active=r['after_peak_active'],peak_released=r['after_peak_released'],after_misses=r['after_misses'],after_mean_ms=r['after_mean_ms'],after_p99_ms=p99,after_p999_ms=p999,after_max_ms=r['after_max_ms'],deadline_ms=deadline,
    osc_sampled_share_pct=100*osc,note_nonosc_sampled_share_pct=100*shared,p99_cost_reduction_needed_pct=100*need,p999_half_deadline_reduction_needed_pct=100*need_half,
    theoretical_p99_if_osc_free_ms=p99*(1-osc),theoretical_p99_if_osc_twice_fast_ms=p99*(1-osc/2),theoretical_p99_if_both_osc_and_note_nonosc_twice_fast_ms=p99*(1-(osc+shared)/2)))
with open('C14b-callback-budget.csv','w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=out[0]);w.writeheader();w.writerows(out)
for r in out:
 if r['taps']==16 and r['notes']==8 and r['buffer']==128 and r['scenario'] in [0,1,3,20,21,22,26,28]:
  print(f"{r['rate']} {r['scenario']:2} {r['wave']:2} active {r['peak_active']:2}, osc {r['osc_sampled_share_pct']:4.1f}%, note-other {r['note_nonosc_sampled_share_pct']:4.1f}%, p99 {r['after_p99_ms']:.3f} / {r['deadline_ms']:.3f}, reduction {r['p99_cost_reduction_needed_pct']:.1f}%, ideal oscillator-zero {r['theoretical_p99_if_osc_free_ms']:.3f}, 2x both {r['theoretical_p99_if_both_osc_and_note_nonosc_twice_fast_ms']:.3f}")
