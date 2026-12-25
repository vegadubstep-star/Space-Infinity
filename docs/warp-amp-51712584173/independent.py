"""Reproduce paired reports from the checked artifact without invoking native executables."""
import pathlib,sys,re,json,csv,hashlib,wave,math,numpy as np
base=pathlib.Path(sys.argv[1]);out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
s=pathlib.Path(__file__).with_name('runner.py').read_text()
cases=(44,46,47,48,49,50,51,52,53);modes=('E','G','G','E')
exec(s[s.index('def read(p):'):s.index('def run(host,mode,label,count=False):')])
def run(host,mode,label,count=False):
    folder=base/f"{host}-{label}"
    log=(folder/"native-run.log").read_text()
    selected=re.findall(r"QA_AGGREGATE_MODE,(\d+),(\d+),(\d+)",log)
    assert len(selected)==len(cases) and {int(sc) for sc,_,_ in selected}==set(cases)
    assert all(int(x)==1 and int(d)==32 for _,x,d in selected)
    amp=re.findall(r"QA_AMP_DEPENDENCIES,(\d+),(\d+)",log)
    assert len(amp)==len(cases) and {int(sc) for sc,_ in amp}==set(cases)
    assert all(int(x)==(mode=="G") for _,x in amp)
    lat={int(sc):int(v) for sc,r,v in re.findall(r"QA_WARP_LATENCY,(\d+),(\d+),(\d+)",log) if int(r)==host}
    assert set(lat)==set(cases) and min(lat.values())>0
    print(host,label,len(cases),"verified cases")
    return folder,log,lat
exec(s[s.index('def db(x):'):s.index('(out/"report.json").write_text')])
for f in ('callbacks','coverage','field-counts','parity'):
    assert read(base/(f+'.csv'))==read(out/(f+'.csv')),f
for f in ('pooled','metrics','trace-groups','matched-groups'):
    a,b=read(base/(f+'.csv')),read(out/(f+'.csv'));assert len(a)==len(b)
    for ar,br in zip(a,b):
        for k in ar:
            if ar[k]!=br[k]:assert math.isclose(float(ar[k]),float(br[k]),rel_tol=1e-10,abs_tol=1e-10),(f,k,ar[k],br[k])
print('All archived rows verified independently against raw data.')
for host in (48000,96000):
    for mode in 'EG':
        v=[r for r in pooled if r['rate']==host and r['mode']==mode and r['group']=='all']
        full=[r for r in pooled if r['rate']==host and r['mode']==mode and r['group']=='full_no_midi']
        print(host,mode,'mean',np.mean([x['mean_ms'] for x in v]),'misses',sum(x['misses'] for x in v),'full misses',sum(x['misses'] for x in full),'max',max(x['max_ms'] for x in v))
