"""Draft design validation only; not native render or listening proof."""
import csv,pathlib,collections
p=pathlib.Path(__file__).parent/'recipes.csv'
r=list(csv.DictReader(p.open()))
assert len(r)==26 and len({x['name'] for x in r})==26
assert len({(x['wave_a'],x['wave_b'],x['oct_a'],x['oct_b'],x['semi_b'],x['taps_a'],x['taps_b'],x['filter_mode'],x['cutoff_hz']) for x in r})==26
for x in r:
    for k in ('wave_a','wave_b'):assert x[k] in ('saw','square','sine','triangle')
    for k in ('taps_a','taps_b'):assert 1<=int(x[k])<=8
    for k in ('attack_s','release_s'):assert 0<float(x[k])<=12
    for k in ('width_a','width_b','detune_a','detune_b','mix','sustain','sub','weight','melt'):assert 0<=float(x[k])<=1
    for k in ('range_a_ct','range_b_ct'):assert 0<=float(x[k])<=120
    for k in ('lfo1_target','lfo2_target'):assert x[k] in ('cutoff','mix','osc1Width','osc2Width')
    assert 80<=float(x['cutoff_hz'])<=16000 and 0<=float(x['res'])<=.95 and -6<=float(x['env_oct'])<=6
    assert 0<=int(x['filter_mode'])<=5
assert any(x['taps_a']==x['taps_b']=='8' for x in r)
print('26 unique original draft parameter recipes; all declared physical bounds valid.')
print('Tap geometry',collections.Counter((x['taps_a'],x['taps_b']) for x in r))
print('Filter modes',collections.Counter(x['filter_mode'] for x in r))
