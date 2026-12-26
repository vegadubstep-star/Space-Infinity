"""Select only the highest actual qualified voice-rate default; never waive misses."""
import hashlib,json,os,re
from pathlib import Path
audit=Path('release/audit')
raw=(audit/'FIGBUG_RATE_PROBE.txt').read_text(encoding='utf-8-sig')
pattern=(r'^FIGBUG_INTEGRATED (.*?) rate=(\d+)x active=(\d+) full=(\d+) '
         r'full_misses=(\d+) source_taps=(\d+) p50=([\d.e+-]+) p99=([\d.e+-]+) '
         r'max=([\d.e+-]+) budget=([\d.e+-]+) misses=(\d+)/(\d+) alloc=(\d+) frees=(\d+) '
         r'peak=([\d.e+-]+) rms=([\d.e+-]+) max_step=([\d.e+-]+)$')
rows=[dict(name=m[1],rate=int(m[2]),active=int(m[3]),full=int(m[4]),full_misses=int(m[5]),source_taps=int(m[6]),p99=float(m[8]),max=float(m[9]),budget=float(m[10]),misses=int(m[11]),callbacks=int(m[12]),alloc=int(m[13]),frees=int(m[14]),peak=float(m[15]),rms=float(m[16]),max_step=float(m[17]))for m in re.finditer(pattern,raw,re.M)]
names={'First Light','Open Water','Analog Stratus','Silk Foundry'}
assert len(rows)==12,rows
coverage={(m[1],int(m[2])):(int(m[3]),int(m[4]))for m in re.finditer(r'^FIGBUG_OSC_COVERAGE (.*?) rate=(\d+)x oscA=(\d+) oscB=(\d+)$',raw,re.M)}
def passes(x):
    return x['active']==24 and x['full']>0 and x['source_taps']>0 and x['full_misses']==x['misses']==x['alloc']==x['frees']==0 and x['peak']>1e-6 and x['max_step']<=.8 and min(coverage.get((x['name'],x['rate']),(0,0)))>0
qualified=[n for n in (4,2,1) if {x['name']for x in rows if x['rate']==n}==names and all(passes(x)for x in rows if x['rate']==n)]
report={'rows':rows,'qualified_rates':qualified}
out=audit/'FIGBUG_RATE_SELECTION.json'
if not qualified:
    out.write_text(json.dumps(report,indent=2)+'\n')
    raise RuntimeError('No rate qualified on real processor; no installer will be delivered.')
rate=qualified[0]
path=Path('native-vst3/Source/PluginProcessor.h')
before=path.read_bytes()
# Preserve the checked-out file's exact bytes except for the single tested
# default value. Four-times is already the preferred default.
needle=b'int diagnosticRenderRate=processingOversampling;'
assert before.count(needle)==1
after=before if rate==4 else before.replace(needle,('int diagnosticRenderRate='+str(rate)+';').encode())
if after!=before:path.write_bytes(after)
report.update(selected_rate=rate,source_header_before=hashlib.sha256(before).hexdigest(),source_header_after=hashlib.sha256(after).hexdigest(),commit=os.environ['GITHUB_SHA'])
out.write_text(json.dumps(report,indent=2)+'\n')
with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8')as fh:fh.write(f'FIGBUG_RATE={rate}\n')
print('SELECTED QUALIFIED RATE',rate,'x; all four actual pad stress cases passed',flush=True)
