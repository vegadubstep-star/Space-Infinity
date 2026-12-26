"""Only invoked after actual native, installer and old/new state rollback checks."""
from pathlib import Path
import hashlib,json,os,re,struct,zipfile
R=Path('release');A=R/'audit';P=R/'audit'
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def singleton(root,pattern):
    a=list(root.rglob(pattern));assert len(a)==1,a;return a[0]
def pe(b, x64=False):
    assert b[:2]==b'MZ'; pos=struct.unpack_from('<I',b,0x3c)[0]
    assert b[pos:pos+4]==b'PE\0\0'
    if x64:assert struct.unpack_from('<H',b,pos+4)[0]==0x8664
setup=R/'SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe'
port=R/'SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip'
old=singleton(R/'rollback0927','SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe')
oldProof=singleton(R/'rollback0927','Provenance.json')
proof=read(oldProof);rollback=read(A/'EXPERIMENTAL_ROLLBACK.json')
assert rollback['state_roundtrip'] and rollback['owner_preserved'] and rollback['fresh_upgrade_remove'] and rollback['old_state_control']
assert 'EXACT VST3 STATE PREFLIGHT PASS' in (A/'STATE_PREFLIGHT.txt').read_text(encoding='utf-8-sig')
assert proof['setup_sha256']==sha(old)==rollback['old_setup_sha256']
assert proof['commit']=='ebf805e2f38e2148f35be90212158c2ee6ec4cd8'
pin=read(A/'EXPERIMENTAL_FACTORY_PIN.json')
assert pin['same_state_bytes']==119 and pin['pinned_archive_sha256']==proof['factory_sha256']
for p in (setup,old):
    with p.open('rb') as f:pe(f.read(4096))
bank=Path('native-vst3/Presets/Space-Infinity-Factory-Batch.zip')
with zipfile.ZipFile(bank) as z:
    assert z.testzip() is None
    manifest=json.loads(z.read('Bank.json'))
    assert manifest['minimum_version']=='0.9.27' and len(manifest['presets'])==119
    assert len({x['name'] for x in manifest['presets']})==119
    for x in manifest['presets']:assert hashlib.sha256(z.read(x['file'])).hexdigest()==x['sha256']
with zipfile.ZipFile(port) as z:
    assert z.testzip() is None
    base='SPACE INFINITY.vst3/Contents/'
    b=z.read(base+'x86_64-win/SPACE INFINITY.vst3')
    pe(b,True);assert hashlib.sha256(b).hexdigest()==rollback['new_binary_sha256'].lower()
    assert hashlib.sha256(z.read(base+'Resources/Space-Infinity-Factory-Batch.zip')).hexdigest()==sha(bank)==proof['factory_sha256']
    for name in ('ATTRIBUTION.md','SALAMANDER-CC-BY-3.0.txt','VSCO-CC0-1.0.txt','DIGITAL_PIANO_PROVENANCE.json','FLUTE_PROVENANCE.json','FIGBUG-GIN-BSD-3-CLAUSE.txt','FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt','FIGBUG-SOURCE-NOTICE.md'):
        assert base+'Resources/Licenses/'+name in z.namelist()
    module=z.read(base+'Resources/moduleinfo.json').decode('utf-8-sig')
    assert re.search(r'"Version"\s*:\s*"0\.9\.28"',module)
native=(A/'NATIVE_TESTS.txt').read_text(encoding='utf-8-sig',errors='replace')
ctest=re.search(r'100% tests passed(?:, 0 tests failed)? out of (\d+)',native)
assert ctest and int(ctest.group(1))>=108,native[-1000:]
factory=read(A/'collection-premium-dry_1.json')
assert len(factory)==119 and all(x['passed'] for x in factory)
hashes={x['name']:x['sha256'] for x in manifest['presets']}
assert all(x['metrics']['native_input_sha256']==hashes[x['name']] for x in factory)
assert 'ACTUAL OLD -> NEW -> OLD INSTALL, STATE AND OWNER DATA ROLLBACK PASS' in (A/'ROLLBACK_TESTS.txt').read_text(encoding='utf-8-sig',errors='replace')

# Actual candidate processor stress results; the workflow passes the selected
# DSP architecture, and the test probes the default production route.
rate=int(os.environ['FIGBUG_RATE']);block=int(os.environ['FIGBUG_BLOCK']);target=int(os.environ['FIGBUG_TARGET_NOTES'])
selection=read(A/'FIGBUG_RATE_SELECTION.json')
delivery=read(A/'DELIVERY_CACHE_REUSE.json')
assert delivery['qualified_source_commit']=='9361cbfcb6724017d7a9ffb4572fa943bdb6daf1' and delivery['qualified_workflow_run']=='51999271597'
assert delivery['delivery_commit']==os.environ['GITHUB_SHA'] and delivery['delivery_run']==os.environ['GITHUB_RUN_ID']
assert delivery['qualified_production_binary_unchanged'] and delivery['independent_host_rebuilt']
assert delivery['after']['vst3_sha256']==rollback['new_binary_sha256'].lower()
assert delivery['before']['vst3_sha256']==delivery['after']['vst3_sha256'] and delivery['before']['smoke_sha256']==delivery['after']['smoke_sha256']
assert sha(A/'QUALIFIED_SOURCE_SELECTION.json')==delivery['pinned_report_sha256']['FIGBUG_RATE_SELECTION.json']
for n,h in delivery['pinned_report_sha256'].items():
    source='PRIOR_'+n if n in ('INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt') else n
    assert sha(A/source)==h,n
assert selection['selected_rate']==rate and selection['selected_block']==block and selection['selected_target']==target and selection['qualification_pending'] is True and selection['commit']==delivery['qualified_source_commit']
assert sha(Path('native-vst3/Source/PluginProcessor.h'))==selection['source_header_after']
assert (rate,block,target)==(1,512,8)
assert selection['probe_source_run']=='51989473600' and selection['probe_source_commit']=='d9d39d79e6b0bdc90668f6aa3c7782181dfec112'
assert sha(A/'FIGBUG_RATE_PROBE.txt')==selection['probe_sha256']
assert sha(A/'FIGBUG_128_REPEAT_MISS.txt')==selection['prior_repeat_miss_sha256']
assert sha(A/'FIGBUG_16NOTE_512_REPEAT_FAIL.txt')==selection['prior_16_failure_sha256']
cache=read(A/'CACHED_BUILD_REUSE.json')
assert cache['after']['vst3_sha256']==rollback['new_binary_sha256'].lower()
assert (cache['cache_reused'] and cache['production_binary_rebuilt'] and cache['test_harness_rebuilt']) or (not cache['cache_reused'] and cache['fresh_build'])
pattern=(r'^FIGBUG_INTEGRATED (?P<name>.*?) rate=(?P<rate>\d+)x target=(?P<target>\d+) block=(?P<block>\d+) active=(?P<active>\d+) full=(?P<full>\d+) '
         r'full_misses=(?P<full_misses>\d+) source_taps=(?P<source_taps>\d+) p50=(?P<p50>[\d.e+-]+) p99=(?P<p99>[\d.e+-]+) '
         r'max=(?P<max>[\d.e+-]+) budget=(?P<budget>[\d.e+-]+) misses=(?P<misses>\d+)/(?P<callbacks>\d+) alloc=(?P<alloc>\d+) frees=(?P<frees>\d+) '
         r'peak=(?P<peak>[\d.e+-]+) rms=(?P<rms>[\d.e+-]+) max_step=(?P<max_step>[\d.e+-]+)$')
raw=(P/'FIGBUG_INTEGRATED.txt').read_text(encoding='utf-8-sig')
def parse(m):
    return {k:v if k=='name'else float(v)if k in ('p50','p99','max','budget','peak','rms','max_step')else int(v)for k,v in m.groupdict().items()}
cases=[parse(m) for m in re.finditer(pattern,raw,re.M)]
repeated=[parse(m) for m in re.finditer(pattern,(P/'FIGBUG_INTEGRATED_REPEAT.txt').read_text(encoding='utf-8-sig'),re.M)]
assert len(repeated)==4 and {x['name']for x in repeated}=={'First Light','Open Water','Analog Stratus','Silk Foundry'},repeated
assert all(x['rate']==rate and x['block']==block and x['active']==target and x['target']==target and x['full']>0 and x['source_taps']>0 and x['full_misses']==x['misses']==x['alloc']==x['frees']==0 and x['peak']>1e-6 and x['max_step']<=.8 for x in repeated),repeated
assert len(cases)==4 and {x['name']for x in cases}=={'First Light','Open Water','Analog Stratus','Silk Foundry'},cases
assert all(x['rate']==rate and x['block']==block and x['active']==target and x['target']==target and x['full']>0 and x['source_taps']>0 and x['full_misses']==x['misses']==x['alloc']==x['frees']==0 and x['peak']>1e-6 and x['max_step']<=.8 for x in cases),cases
selection['qualification_pending']=False
selection['qualified_configs']=[{'rate':rate,'block':block,'target':target}]
selection['qualified_rates']=[rate]
selection['fresh_cases']=cases
selection['fresh_repeat_cases']=repeated
(A/'FIGBUG_RATE_SELECTION.json').write_text(json.dumps(selection,indent=2)+'\n')
rows='\n'.join(f"{x['name']}: p99 {x['p99']:.3f} ms, deadline {x['budget']:.3f} ms, {x['misses']}/{x['callbacks']} callbacks missed, {x['full']} callbacks with {target} active notes." for x in cases)
tight=[x for x in selection['rows'] if x['rate']==rate and x['target']==16 and x['block']==128]
tight_misses=sum(x['misses']for x in tight)
tight_total=sum(x['callbacks']for x in tight)
notice=f"""SPACE INFINITY 0.9.28 — WINDOWS x64 EIGHT-VOICE CORE TEST
Private FL Studio evaluation build — not a final commercial release.
BSD-3-Clause FigBug/Gin-derived native interpolation and detuned stereo stack.
Existing Infinity wavetable data and downstream A/B Melt, analogue/ZDF filters,
effects, GUI, stable parameter IDs and 119 original factory state files retained.
Scope: basic eligible 2–8 tap manual/modern/clean wavetable routing, no warp,
WT spread or alternative stack geometry. Basic mode's neutral blend uses Gin's equal-power
mix; Infinity's existing blend and voice-local detune modulation are retained
as adaptations. Ensemble mode uses the same Gin wavetable renderer with Infinity's established centre-anchored phase, detune and mix to protect mono body. This is not a bit-identical copy of upstream timbre. Other advanced paths remain legacy;
9–16 unison taps remain available for existing sessions but are not CPU-qualified.
Selected {rate}x voice-rate architecture and {block}-sample buffer at 48 kHz (4x preferred; a lower factor is used only if it passed actual deadline gates, with native factory audio checked). Measured native processor basic pad
stress (three dry, one factory-FX-enabled), real factory-derived envelopes/filters,
both oscillators at 8 taps, {target} overlapping MIDI notes (no imposed voice cap):
{rows}
Historical evidence: the 16-note initial 128-sample probe measured {tight_misses}/{tight_total} missed deadlines, but the compiled-default 128-sample repeat missed one callback (2.679 ms versus 2.667 ms). The historical 16-note 512 probe had 0/1200 misses; a fresh compiled-default 512 repeat on a slower runner recorded 45/300 misses on its third pad, Analog Stratus. Both oscillator coverage counts and audio metrics were intact. That heavier 16-note case is not qualified. This delivery qualifies two overlapping four-note chords, eight MIDI notes total, with all eight true unison taps on EACH oscillator (up to 128 simultaneous oscillator taps), and no imposed voice cap. Both fresh 512-sample production-default repeats passed all four pad cases. The prior reports were measured before the mono-anchor correction and are historical, not proof of the changed DSP. Their verified source hashes are included; 12-, 16- and 24-note overlaps are not claimed fixed.
Only the selected buffer/configuration above is specifically
repeated and qualified by this private test. In FL Studio start at the selected
buffer or larger. The 128-sample setting is not claimed fixed if misses were
measured. All rate/buffer probe data is included.
The standalone source engine previously passed 2,880 Windows callbacks with no
deadline misses. This does not guarantee results on your FL Studio computer,
with different effect combinations, other presets, or different buffers.
Before installation close DAWs and back up user presets, samples and FL Studio
projects. Install the Windows setup and rescan VST3; begin testing on a copy of
a saved project. To revert, close DAWs, uninstall the new version and run the
included verified 0.9.27 rollback setup, then open your backed-up project.
Actual old -> new -> old installation/state/owner-file safety was tested in
an independent VST3 host, not FL Studio. No macOS installer. The original
0.9.27 manual covers unchanged controls. Third-party notices are included.
Qualified DSP source {delivery['qualified_source_commit']}; qualification run {delivery['qualified_workflow_run']}. Delivery-only host/installer verification source {os.environ['GITHUB_SHA']}; packaging run {os.environ['GITHUB_RUN_ID']}. Exact VST3 and smoke hashes were verified unchanged; the independent VST3 state harness was rebuilt to flush valid host automation and check old-to-old before old-to-new-to-old.
"""
out=R/'Space-Infinity-0.9.28-Windows-x64-FigBug-8Voice-Test.zip'
files={'Windows/SPACE_INFINITY_0.9.28_Windows_x64_Setup.exe':setup,
       'Windows/SPACE_INFINITY_0.9.28_Windows_x64_VST3.zip':port,
       'Rollback/SPACE_INFINITY_0.9.27_Windows_x64_Setup.exe':old,
       'Rollback/0.9.27-Provenance.json':oldProof,
       'Documentation/Space-Infinity-0.9.27-User-Manual.pdf':Path('docs/Space-Infinity-0.9.27-User-Manual.pdf'),
       'Licenses/FIGBUG-GIN-BSD-3-CLAUSE.txt':Path('native-vst3/ThirdParty/FigBug/Gin/LICENSE'),
       'Licenses/FIGBUG-WAVETABLE-BSD-3-CLAUSE.txt':Path('native-vst3/ThirdParty/FigBug/Wavetable/LICENSE'),
       'Licenses/FIGBUG-SOURCE-NOTICE.md':Path('native-vst3/ThirdParty/FigBug/README.md')}
for name in ['NATIVE_TESTS.txt','FACTORY_AUDIO_AUDIT.txt','collection-premium-dry_1.json','INSTALLER_TESTS.txt','ROLLBACK_TESTS.txt','EXPERIMENTAL_ROLLBACK.json','EXPERIMENTAL_FACTORY_PIN.json','FIGBUG_INTEGRATED.txt','FIGBUG_RATE_PROBE.txt','FIGBUG_RATE_SELECTION.json','FIGBUG_PREVIOUS_SELECTION.json','FIGBUG_128_REPEAT_MISS.txt','FIGBUG_16NOTE_512_SELECTION.json','FIGBUG_16NOTE_512_REPEAT_FAIL.txt','CACHED_BUILD_REUSE.json','FIGBUG_INTEGRATED_REPEAT.txt','QUALIFIED_SOURCE_SELECTION.json','DELIVERY_CACHE_REUSE.json','PRIOR_INSTALLER_TESTS.txt','PRIOR_ROLLBACK_TESTS.txt','STATE_PREFLIGHT.txt']:
    files['Reports/'+name]=A/name
provenance={'commit':delivery['qualified_source_commit'],'workflow_run':os.environ['GITHUB_RUN_ID'],'delivery_commit':os.environ['GITHUB_SHA'],'qualification_workflow_run':delivery['qualified_workflow_run'],'private_test':True,'full_release_qualified':False,'basic_eight_voice_pad_test_passed':True,'rate_multiplier':rate,'buffer_samples':block,'qualified_notes':target,'native_tests':int(ctest.group(1)),'factory_states':119,'factory_sha256':sha(bank),'setup_sha256':sha(setup),'portable_sha256':sha(port),'rollback_setup_sha256':sha(old),'probe_source_commit':selection['probe_source_commit'],'probe_source_run':selection['probe_source_run'],'prior_16_source_run':selection['prior_16_source_run'],'prior_16_source_commit':selection['prior_16_source_commit'],'cache_reused':cache['cache_reused'],'misses':sum(x['misses'] for x in cases+repeated),'callbacks':sum(x['callbacks'] for x in cases+repeated)}
sums=''.join(f'{sha(p)}  {n}\n' for n,p in files.items())
with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=1,allowZip64=True) as z:
    for n,p in files.items():z.write(p,n)
    z.writestr('READ ME FIRST.txt',notice)
    z.writestr('SHA256SUMS.txt',sums)
    z.writestr('Provenance.json',json.dumps(provenance,indent=2))
with zipfile.ZipFile(out) as z:assert z.testzip() is None
print(notice);print('VERIFIED FIGBUG TEST ZIP',out, out.stat().st_size,sha(out),flush=True)
