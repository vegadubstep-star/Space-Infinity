"""Native paired sample research; does not authorize a sound-mode change."""
import csv, json, pathlib, sys, wave, hashlib, statistics
import numpy as np
root=pathlib.Path(sys.argv[1])
rows=list(csv.DictReader((root/'native-sample-pitch.csv').open()))
def get_pcm(row):
    f=root/f"native-sample-{row['case']}-m{row['mode']}-t{row['trial']}.wav"
    with wave.open(str(f),'rb') as w:
        assert w.getnchannels()==2 and w.getsampwidth()==3 and w.getframerate()==int(row['rate']), f
        raw=w.readframes(w.getnframes())
    p=np.frombuffer(raw,dtype=np.uint8).reshape(-1,3).astype(np.int32)
    x=p[:,0]|(p[:,1]<<8)|(p[:,2]<<16)
    x=(x^(1<<23))-(1<<23)
    return x.reshape(-1,2).astype(np.float64)/(1<<23),hashlib.sha256(raw).hexdigest()
def db(x):return 20*np.log10(max(float(x),1e-15))
def metrics(x,rate):
    rms=np.sqrt(np.mean(x*x));peak=np.max(np.abs(x))
    step=np.abs(np.diff(x,axis=0));accel=np.abs(np.diff(x,n=2,axis=0))
    left,right=x.T
    stereo=np.dot(left,right)/max(1e-30,np.linalg.norm(left)*np.linalg.norm(right))
    freq=np.fft.rfftfreq(len(x),1/rate)
    power=np.sum(np.abs(np.fft.rfft(x*np.hanning(len(x))[:,None],axis=0))**2,axis=1)
    total=np.sum(power)
    bands={f'{lo}-{hi}':float(np.sum(power[(freq>=lo)&(freq<hi)])/max(total,1e-30))
           for lo,hi in [(20,120),(120,500),(500,2000),(2000,8000),(8000,20000)]}
    return dict(rms=float(rms),peak=float(peak),crest_db=db(peak)-db(rms),correlation=float(stereo),
                max_step=float(np.max(step)),p999_step=float(np.quantile(step,.999)),
                max_accel=float(np.max(accel)),p999_accel=float(np.quantile(accel,.999)),bands=bands)
report=[];bad=[];groups={}
for row in rows:groups.setdefault(int(row['case']),[]).append(row)
if sorted(groups)!=list(range(88)):bad.append(f'expected 88 case IDs, actual {sorted(groups)}')
for case,rr in sorted(groups.items()):
    rr.sort(key=lambda r:int(r['trial']))
    expected=['0','1','1','0'] if len(rr)==4 else ['0','1']
    if [r['mode'] for r in rr]!=expected:bad.append(f'case {case}: trial order');continue
    a,ha=get_pcm(rr[0]);b,hb=get_pcm(rr[1])
    if a.shape!=b.shape:bad.append(f'case {case}: frame size');continue
    if len(rr)==4:
        b2,hb2=get_pcm(rr[2]);a2,ha2=get_pcm(rr[3])
        if ha!=ha2 or hb!=hb2:bad.append(f'case {case}: repeat PCM not deterministic')
    if any(int(r['new_calls']) or int(r['new_bytes']) or int(r['delete_calls']) for r in rr):bad.append(f'case {case}: allocations')
    if any(int(r['wide_seam_frames']) for r in rr if r['mode']=='0'):bad.append(f'case {case}: baseline modified')
    wide=int(rr[1]['wide_seam_frames'])
    if not wide and ha!=hb:bad.append(f'case {case}: untouched guard PCM changed')
    if any(rr[0][k]!=r[k] for r in rr for k in ('peak_active','peak_released','final_active')):bad.append(f'case {case}: note-count difference')
    rate=int(rr[0]['rate']);scenario=int(rr[0]['scenario'])
    # Held-loop window excludes onset and release. This describes native
    # host-output derivatives, not automatically classified clicks.
    start=int(rate*.1);stop=int(rate*1.45)
    x=a[start:stop];y=b[start:stop]
    m,n=metrics(x,rate),metrics(y,rate)
    eventwindows=[]
    f=root/f'native-sample-{case}-m0-t0-events.csv'
    for event in csv.DictReader(f.open()):
        if event['event']=='callback':continue
        at=int(event['frame']);lo=max(0,at-int(rate*.02));hi=min(len(a),at+int(rate*.02))
        if hi-lo<3:continue
        q=metrics(a[lo:hi],rate);z=metrics(b[lo:hi],rate)
        eventwindows.append(dict(event=event['event'],frame=at,step_delta_db=db(z['max_step'])-db(q['max_step']),accel_delta_db=db(z['max_accel'])-db(q['max_accel'])))
    timing={}
    for k in ('mean_ms','p50_ms','p95_ms','p99_ms','p999_ms','max_ms'):
        timing[k]=[statistics.median(float(r[k]) for r in rr if r['mode']==mode) for mode in ('0','1')]
    report.append(dict(case=case,rate=rate,scenario=scenario,fixture=int(rr[0]['fixture']),octave=int(rr[0]['octave']),reverse=int(rr[0]['reverse']),
        repetitions=len(rr),before_pcm_sha256=ha,after_pcm_sha256=hb,modified_internal_frames=wide,metrics_before=m,metrics_after=n,
        held_rms_delta_db=db(n['rms'])-db(m['rms']),step_delta_db=db(n['max_step'])-db(m['max_step']),accel_delta_db=db(n['max_accel'])-db(m['max_accel']),
        null_rms=float(np.sqrt(np.mean((x-y)**2))),eventwindows=eventwindows,timing=timing,
        deadline_ms=float(rr[0]['deadline_ms']),misses=[sum(int(r['misses']) for r in rr if r['mode']==k) for k in ('0','1')]))
modified=[r for r in report if r['modified_internal_frames']>0]
if not modified:bad.append('research guard never exercised')
for reverse in (0,1):
    for octave in (1,2,3):
        if not any(r['reverse']==reverse and r['octave']==octave and r['scenario']==0 for r in modified):bad.append(f'no actual held seam coverage for reverse={reverse}, octave={octave}')
out=dict(warning='Research only. Native rendered host audio, no device/DAW playback, no listening. Max/percentile derivatives can include intentional transients.',cases=len(report),modified_cases=len(modified),errors=bad,rows=report)
(root/'sample-pitch-comparison.json').write_text(json.dumps(out,indent=2))
print(f'Native sample research {len(report)} pairs, {len(modified)} exercised, errors {bad}')
if bad:raise SystemExit(1)
