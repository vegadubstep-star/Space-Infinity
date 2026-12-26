"""Prefer the largest qualified overlap, then highest voice-rate and smallest tested recording buffer."""
import hashlib,json,os,re
from pathlib import Path
audit=Path('release/audit')
raw=(audit/'FIGBUG_RATE_PROBE.txt').read_text(encoding='utf-8-sig')
pattern=(r'^FIGBUG_INTEGRATED (?P<name>.*?) rate=(?P<rate>\d+)x target=(?P<target>\d+) block=(?P<block>\d+) active=(?P<active>\d+) full=(?P<full>\d+) '
         r'full_misses=(?P<full_misses>\d+) source_taps=(?P<source_taps>\d+) p50=(?P<p50>[\d.e+-]+) p99=(?P<p99>[\d.e+-]+) '
         r'max=(?P<max>[\d.e+-]+) budget=(?P<budget>[\d.e+-]+) misses=(?P<misses>\d+)/(?P<callbacks>\d+) alloc=(?P<alloc>\d+) frees=(?P<frees>\d+) '
         r'peak=(?P<peak>[\d.e+-]+) rms=(?P<rms>[\d.e+-]+) max_step=(?P<max_step>[\d.e+-]+)$')
def parse(m):
    return {k:v if k=='name'else float(v)if k in ('p50','p99','max','budget','peak','rms','max_step')else int(v)for k,v in m.groupdict().items()}
rows=[parse(m)for m in re.finditer(pattern,raw,re.M)]
names={'First Light','Open Water','Analog Stratus','Silk Foundry'}
assert len(rows)==72,rows
coverage={(m[1],int(m[2]),int(m[3]),int(m[4])):(int(m[5]),int(m[6]))for m in re.finditer(r'^FIGBUG_OSC_COVERAGE (.*?) rate=(\d+)x target=(\d+) block=(\d+) oscA=(\d+) oscB=(\d+)$',raw,re.M)}
def passes(x):
    return x['active']==x['target'] and x['full']>0 and x['source_taps']>0 and x['full_misses']==x['misses']==x['alloc']==x['frees']==0 and x['peak']>1e-6 and x['max_step']<=.8 and min(coverage.get((x['name'],x['rate'],x['target'],x['block']),(0,0)))>0
qualified=[]
for target in (24,16):
    for rate in (4,2,1):
        for block in (128,256,512):
            cases=[x for x in rows if x['rate']==rate and x['block']==block and x['target']==target]
            if len(cases)==4 and {x['name']for x in cases}==names and all(passes(x)for x in cases):qualified.append({'rate':rate,'block':block,'target':target})
report={'rows':rows,'qualified_configs':qualified,'qualified_rates':sorted({x['rate']for x in qualified},reverse=True)}
out=audit/'FIGBUG_RATE_SELECTION.json'
if not qualified:
    out.write_text(json.dumps(report,indent=2)+'\n')
    raise RuntimeError('No tested rate/buffer qualified on the real processor; no installer will be delivered.')
rate=qualified[0]['rate'];block=qualified[0]['block'];target=qualified[0]['target']
path=Path('native-vst3/Source/PluginProcessor.h')
before=path.read_bytes()
needle=b'int diagnosticRenderRate=processingOversampling;'
assert before.count(needle)==1
after=before if rate==4 else before.replace(needle,('int diagnosticRenderRate='+str(rate)+';').encode())
if after!=before:path.write_bytes(after)
report.update(selected_rate=rate,selected_block=block,selected_target=target,source_header_before=hashlib.sha256(before).hexdigest(),source_header_after=hashlib.sha256(after).hexdigest(),commit=os.environ['GITHUB_SHA'])
out.write_text(json.dumps(report,indent=2)+'\n')
with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8')as fh:fh.write(f'FIGBUG_RATE={rate}\nFIGBUG_BLOCK={block}\nFIGBUG_TARGET_NOTES={target}\n')
print('SELECTED QUALIFIED RATE',rate,'x, buffer',block,'overlapping notes',target,'; all four actual pad stress cases passed',flush=True)
