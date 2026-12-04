"""Collect completed local evidence; refuses incomplete renders or test logs."""
import argparse,gzip,hashlib,json,re,subprocess
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('measurements',type=Path);parser.add_argument('test_log',type=Path);parser.add_argument('fx_log',type=Path);args=parser.parse_args();root=Path(__file__).resolve().parents[2]
report=json.loads((root/'docs/sound-usability/BANK_REPORT.json').read_text());assert report['status']=='passed' and report['native_versions']==['0.9.8'] and report['presets']==300 and report['scenes']==1200 and not report['errors']
tests=args.test_log.read_text();assert '100% tests passed' in tests and re.search(r'(?:0 tests failed|tests passed) out of 33\b',tests) and 'SpaceInfinityStudioWorkflow' in tests
fx=args.fx_log.read_text();assert 'All 15 original effect paths verified; largest sample delta 0.0000000000' in fx
source=json.loads((root/'docs/appearance/SPACESTACK_SOURCE.json').read_text());suite=root/'native-vst3/Source/SpaceStack'
for name,digest in source['dsp_sha256'].items():assert hashlib.sha256((suite/name).read_bytes()).hexdigest()==digest,name
for name,digest in source['modulation_binding_adaptations_098']['files'].items():assert hashlib.sha256((suite/name).read_bytes()).hexdigest()==digest,name
compatibility=json.loads((root/'docs/studio-workflow/PARAMETER_COMPATIBILITY.json').read_text());assert compatibility['same_ids_order_defaults_ranges_and_choices']
assets=json.loads((root/'docs/studio-workflow/ASSET_PRESERVATION.json').read_text());assert assets['source_assets_preserved'] and assets['factory_names_and_keys_preserved']
recheck=json.loads((root/'docs/studio-workflow/FILTER_OPEN_RECHECK.json').read_text());assert recheck['status']=='native_recheck_passed' and recheck['presets']==5 and recheck['supplemental_scenes']==20
rows={}
for path in args.measurements.glob('part-*/Measurements.json'):
 for row in json.loads(path.read_text())['presets']:assert row['key'] not in rows;rows[row['key']]=row
assert len(rows)==300
before={r['key']:r for r in json.loads(gzip.decompress(subprocess.check_output(['git','show','fa4d553:docs/sound-usability/NATIVE_MEASUREMENTS.json.gz'],cwd=root)))['presets']};refinements=json.loads((root/'docs/studio-workflow/REFINEMENTS.json').read_text())['explicit_voicing_refinements']
comparison={key:{'name':rows[key]['name'],'before_band_energy_ratios':before[key]['phrase']['band_energy_ratios'],'after_band_energy_ratios':rows[key]['phrase']['band_energy_ratios']} for key in refinements}
result={'status':'local_passed','native_version':'0.9.8','native_regressions':33,'presets':300,'final_scenes':1200,'maximum_true_peak_4x':report['maximum_true_peak'],'open_macro_difference_db':report['open_macro_difference_db'],'similarity_candidates':report['similarity_candidates'],'host_parameters_preserved':10532,'unaltered_suite_dsp_and_helpers':len(source['dsp_sha256']),'suite_effects_verified':15,'suite_maximum_sample_delta':0,'embedded_sample_table_ir_and_names_preserved':True,'explicit_voicing_measurements':comparison,'local_test_log_sha256':hashlib.sha256(args.test_log.read_bytes()).hexdigest(),'fx_test_log_sha256':hashlib.sha256(args.fx_log.read_bytes()).hexdigest(),'bank_report_sha256':hashlib.sha256((root/'docs/sound-usability/BANK_REPORT.json').read_bytes()).hexdigest(),'windows_preview':{'status':'pending'},'limits':'Native measurements and feature similarity are diagnostics, not a subjective guarantee that every sound is perfect. Open compensation is bounded; natural attack and peak headroom constrain loudness matching.'}
result['filter_endpoint_rechecks']=report['filter_endpoint_rechecks']
(root/'docs/studio-workflow/VALIDATION.json').write_text(json.dumps(result,indent=2)+'\n');print('Collected completed local evidence: 33 regressions, 300 presets, 1200 retained scenes plus 20 filter rechecks, 15 source-identical FX paths')
