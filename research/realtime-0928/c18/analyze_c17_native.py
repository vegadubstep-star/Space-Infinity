"""Reanalyse actual C17 native evidence archives, not synthetic fixtures."""
import csv,json,pathlib,wave,statistics as st,sys
import numpy as np
base=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else 'rt-followup')
out=pathlib.Path(sys.argv[2] if len(sys.argv)>2 else 'rt-followup/candidate18')
def pcm(p):
    with wave.open(str(p),'rb') as f:
        assert f.getsampwidth()==3 and f.getnchannels()==2
        rate=f.getframerate();data=np.frombuffer(f.readframes(f.getnframes()),np.uint8).reshape(-1,3).astype(np.int32)
    x=data[:,0]|(data[:,1]<<8)|(data[:,2]<<16)
    return rate,((x^(1<<23))-(1<<23)).reshape(-1,2).astype(np.float64)/2**23
def db(x):return 20*np.log10(max(float(x),1e-15))
def peak(d):
    k=np.unravel_index(np.argmax(np.abs(d)),d.shape)
    return int(k[0]),int(k[1]),float(abs(d[k]))
summaries={}; rows=[]
for platform in ['win','mac']:
    path=base/f'{platform}17-evidence'
    old=base/f'{platform}16-evidence'
    a=json.loads((path/'audit/collection-premium-dry_1.json').read_text())
    b={i['id']:i for i in json.loads((old/'audit/collection-premium-dry_1.json').read_text())}
    inputeq=pcmeq=pcmct=regions=missregions=misses=0;bad=[]
    for i in a:
        m=i['metrics'];o=b[i['id']]['metrics']
        inputeq+=m['native_input_sha256']==o['native_input_sha256']
        for k in ['low','mid','high','chord','wet_mid']:
            if k not in m:continue
            regions+=1
            for ch in ['left','right']:
                name=f'audio_{ch}_sha256'
                pcmct+=1;pcmeq+=m[k][name]==o[k][name]
            n=m[k]['full_callback_timing']['deadline_misses']
            if n:missregions+=1;misses+=n;bad.append((n,i['name'],k))
    summaries[platform]={'factory':dict(presets=len(a),passed=sum(i['passed'] for i in a),input_hash_exact=inputeq,channel_pcm_hashes=pcmct,pcm_hash_exact=pcmeq,regions=regions,regions_with_misses=missregions,misses=misses,affected_regions=bad)}
    d=path/'realtime/sample-pitch'
    comp=json.loads((d/'sample-pitch-comparison.json').read_text())
    summaries[platform]['sample_pairs']={'cases':comp['cases'],'guard_exercised':comp['modified_cases'],'errors':comp['errors'],'pcm_changed':sum(x['before_pcm_sha256']!=x['after_pcm_sha256'] for x in comp['rows'])}
    for r in comp['rows']:
        if r['scenario']!=0 or r['fixture']!=2 or r['octave']!=1:continue
        idx=r['case']
        sr,x=pcm(d/f'native-sample-{idx}-m0-t0.wav')
        sr2,y=pcm(d/f'native-sample-{idx}-m1-t1.wav')
        assert sr==sr2==r['rate']
        start,stop=int(sr*.1),int(sr*1.45)
        x,y=x[start:stop],y[start:stop]
        da=np.diff(x,n=2,axis=0);dbb=np.diff(y,n=2,axis=0)
        i,j,pa=peak(da);k,l,pb=peak(dbb)
        # Quantify local effect at both maxima. Raw derivative is a diagnostic,
        # not a proof of an audible discontinuity. The exact null can include
        # downstream filter memory, not just the original seam.
        row=dict(platform=platform,case=idx,rate=sr,reverse=r['reverse'],
                 before_max_time_s=(start+i+1)/sr,after_max_time_s=(start+k+1)/sr,
                 before_max_accel=pa,after_max_accel=pb,
                 before_at_after_max=abs(da[k,l]),after_at_before_max=abs(dbb[i,j]),
                 null_at_after_max=abs(dbb[k,l]-da[k,l]),after_peak_delta_db=db(pb)-db(pa),
                 rms_delta_db=r['held_rms_delta_db'],
                 p999_accel_delta_db=db(r['metrics_after']['p999_accel'])-db(r['metrics_before']['p999_accel']))
        # At peak, is changed output acceleration materially different from baseline?
        rows.append(row)
    a=list(csv.DictReader((path/'realtime/kernel/kernel-native.csv').open()))
    def kernel(b):
        return dict(cases=len(b),exact=sum(int(x['parity_ok']) for x in b),prior_misses=sum(int(x['prior_misses']) for x in b),
            new_misses=sum(int(x['new_misses']) for x in b), max_error=max(float(x['max_abs_error']) for x in b),
            median_gain_pct={k:st.median(100*(1-float(x['new_'+k])/float(x['prior_'+k])) for x in b) for k in ['p50_ms','p95_ms','p99_ms','p999_ms','max_ms']})
    summaries[platform]['kernel_by_wave_taps']={f'{wave}/{taps}':kernel([x for x in a if x['wave']==wave and x['taps_per_osc']==taps]) for wave,taps in sorted({(x['wave'],x['taps_per_osc']) for x in a})}
with (out/'C17-sample-chirp-maxima.csv').open('w') as f:
    w=csv.DictWriter(f,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
(out/'C17-native-factory-kernel.json').write_text(json.dumps(summaries,indent=2)+'\n')
print(json.dumps(summaries,indent=2))
for row in rows:print(row)
