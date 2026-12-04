"""Merge native regression results and require complete final passing evidence."""
import argparse
import hashlib
import json
import re
from pathlib import Path
parser = argparse.ArgumentParser()
parser.add_argument('full_run', type=Path)
parser.add_argument('recheck', type=Path)
parser.add_argument('pictures', type=Path)
parser.add_argument('build', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
results = {}
pattern = r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+(Passed|\*\*\*Failed|\*\*\*Not Run)'
for log in (args.full_run, args.recheck):
    for name, status in re.findall(pattern, log.read_text()):
        results[name] = status
assert len(results) == 33, (len(results), sorted(results))
assert all(state == 'Passed' for state in results.values()), results
assert '100% tests passed' in args.recheck.read_text()
compat = json.loads((root / 'docs/control-response/PARAMETER_COMPATIBILITY.json').read_text())
assert compat['parameter_count'] == 10532 and compat['same_ids_order_defaults_ranges_choices_and_init']
for name in ('01_Main', '02_FX_Overview', '03_Gate', '05_Sampler_and_Granular', '06_Sampler_with_Oscillator', '10_Engine_Expression', '11_Engine_Wavetable', '12_Engine_Analogue_Lab', '13_Engine_Pitch'):
    assert (args.pictures / (name + '.png')).is_file(), name
for scale in (100, 125, 150, 175, 200):
    assert (args.pictures / f'Scale_Main_{scale}.png').is_file(), scale
source = json.loads((root / 'docs/appearance/SPACESTACK_SOURCE.json').read_text())
for name, checksum in source['dsp_sha256'].items():
    assert hashlib.sha256((root / 'native-vst3/Source/SpaceStack' / name).read_bytes()).hexdigest() == checksum, name
for name, checksum in source['modulation_binding_adaptations_098']['files'].items():
    assert hashlib.sha256((root / 'native-vst3/Source/SpaceStack' / name).read_bytes()).hexdigest() == checksum, name
build = args.build.read_text()
for target in ('SpaceInfinity_VST3', 'SpaceInfinity_Standalone'):
    assert 'Built target ' + target in build, target
report = {
    'status': 'local_passed',
    'date': '2026-12-04',
    'native_version': '0.9.8 development',
    'host_parameters_preserved': 10532,
    'regressions': 33,
    'tests': results,
    'test_scope': 'Full suite plus final targeted rechecks after replacing obsolete property/coordinate assertions with actual gesture and placement checks. The missed AirwavePad process launch during relinking is rerun after the build.',
    'screenshots': len(list(args.pictures.glob('*.png'))),
    'raster_and_transform_scales': [100, 125, 150, 175, 200],
    'original_suite_dsp_helper_files_preserved': len(source['dsp_sha256']),
    'windows_fl_studio_host_validation': 'pending; synthetic transforms and Linux native renders do not establish physical Windows DPI / mouse capture behavior',
    'distribution': 'held at owner request; no installer or public release sent',
    'evidence_sha256': {path.name: hashlib.sha256(path.read_bytes()).hexdigest() for path in (args.full_run, args.recheck, args.build)},
}
(root / 'docs/control-response/VALIDATION.json').write_text(json.dumps(report, indent=2) + '\n')
print(f"Verified {len(results)} passing regressions, 10532 preserved host parameters, all pages and five scales; Windows host validation remains pending.")
