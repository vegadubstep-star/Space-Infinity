"""Reuse the hash-verified prior same-engine probe; prefer a 512-sample buffer with measured headroom after the 128-sample repeat miss."""
import hashlib,json,os,re
from pathlib import Path
import shutil,subprocess

audit=Path('release/audit')
previous=Path('release/prior-probe/release/audit')
prior_commit='d9d39d79e6b0bdc90668f6aa3c7782181dfec112'
prior_run='51989473600'
assert subprocess.check_output(['git','rev-parse','HEAD^'],text=True).strip()==prior_commit
subprocess.run(['git','diff','--quiet','HEAD^','HEAD','--','native-vst3'],check=True)
pinned={'FIGBUG_RATE_PROBE.txt':'d6f9cbbafb88e389ce9dfcf09c855edba190886a2a09797d9a2e871491ef11a6',
        'FIGBUG_RATE_SELECTION.json':'63ca99446278f3fc7f34a6ba0ff30a2455e21d71219b5cb220a100792f02205c',
        'FIGBUG_INTEGRATED.txt':'74fd8d2d6327037a5722b242cd014211025c01046a1967ef89aa541c711e890f'}
for filename,digest in pinned.items():
    assert hashlib.sha256((previous/filename).read_bytes()).hexdigest()==digest,filename
prior=json.loads((previous/'FIGBUG_RATE_SELECTION.json').read_text(encoding='utf-8-sig'))
assert prior['commit']==prior_commit and prior['selected_rate']==1 and prior['selected_target']==16 and prior['selected_block']==128
assert {'rate':1,'block':512,'target':16} in prior['qualified_configs']
shutil.copyfile(previous/'FIGBUG_RATE_PROBE.txt',audit/'FIGBUG_RATE_PROBE.txt')
shutil.copyfile(previous/'FIGBUG_RATE_SELECTION.json',audit/'FIGBUG_PREVIOUS_SELECTION.json')
shutil.copyfile(previous/'FIGBUG_INTEGRATED.txt',audit/'FIGBUG_128_REPEAT_MISS.txt')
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
        for block in (512,256,128):
            cases=[x for x in rows if x['rate']==rate and x['block']==block and x['target']==target]
            if len(cases)==4 and {x['name']for x in cases}==names and all(passes(x)for x in cases):qualified.append({'rate':rate,'block':block,'target':target})
report={'rows':rows,'qualified_configs':qualified,'qualified_rates':sorted({x['rate']for x in qualified},reverse=True)}
out=audit/'FIGBUG_RATE_SELECTION.json'
if not qualified:
    out.write_text(json.dumps(report,indent=2)+'\n')
    raise RuntimeError('No tested rate/buffer qualified on the real processor; no installer will be delivered.')
rate=qualified[0]['rate'];block=qualified[0]['block'];target=qualified[0]['target']
assert (rate,block,target)==(1,512,16),(rate,block,target)
path=Path('native-vst3/Source/PluginProcessor.h')
before=path.read_bytes()
needle=b'int diagnosticRenderRate=processingOversampling;'
assert before.count(needle)==1
assert hashlib.sha256(before).hexdigest()==prior['source_header_before']
after=before if rate==4 else before.replace(needle,('int diagnosticRenderRate='+str(rate)+';').encode())
assert hashlib.sha256(after).hexdigest()==prior['source_header_after']
if after!=before:path.write_bytes(after)
report.update(selected_rate=rate,selected_block=block,selected_target=target,source_header_before=hashlib.sha256(before).hexdigest(),source_header_after=hashlib.sha256(after).hexdigest(),commit=os.environ['GITHUB_SHA'],probe_source_commit=prior_commit,probe_source_run=prior_run,probe_sha256=pinned['FIGBUG_RATE_PROBE.txt'],prior_repeat_miss_sha256=pinned['FIGBUG_INTEGRATED.txt'],selection_reason='Conservative 512-sample buffer after one 128-sample repeat deadline miss; engine source unchanged; previous 512 probe passed all four cases.')
out.write_text(json.dumps(report,indent=2)+'\n')
with open(os.environ['GITHUB_ENV'],'a',encoding='utf-8')as fh:fh.write(f'FIGBUG_RATE={rate}\nFIGBUG_BLOCK={block}\nFIGBUG_TARGET_NOTES={target}\n')
print('SELECTED QUALIFIED RATE',rate,'x, buffer',block,'overlapping notes',target,'; all four actual pad stress cases passed',flush=True)
