"""Validate the 4x development pass without rewriting historical 2x evidence."""
import argparse
import gzip
import hashlib
import json
import math
import re
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('inventory', type=Path)
parser.add_argument('build_log', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
out = root / 'docs/fourx-sound'

def read(path):
    return json.loads(path.read_text())

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

rows = json.loads(gzip.decompress((out / 'SCENARIOS.json.gz').read_bytes()))
assert [r['id'] for r in rows] == list(range(1, 501))
assert all(r['passed'] and not r['failures'] for r in rows)
metrics = [m for r in rows for m in
           ([r['metrics']['normal'], r['metrics']['stress']]
            if r['group'] == 'factory preset' else [r['metrics']])]
assert all(m['finite'] and math.isfinite(m['true_peak_4x'])
           and m['rms'] > 1e-6 and m['peak'] <= 1.00001
           and m['true_peak_4x'] <= 1.002 for m in metrics)
bank = [r for r in rows if r['group'] == 'factory preset']
catalogue = read(root / 'native-vst3/Presets/Installed094.json')
assert len(bank) == 300
assert {r['metrics']['key'] for r in bank} == set(catalogue['settings'])
base = json.loads(gzip.decompress(
    (root / 'docs/control-response/PARAMETER_AUDIT.json.gz').read_bytes()))['parameters']
current = read(args.inventory)['parameters']
assert len(base) == len(current) == 10532
for x, y in zip(base, current):
    for key in ('id', 'name', 'type', 'minimum', 'maximum', 'host_default', 'init_value', 'choices'):
        assert x.get(key) == y.get(key), (y['id'], key)
tests = {}
for filename, count in [('Native-Initial-27.txt', 27), ('Native-Final-7.txt', 7)]:
    log = (out / filename).read_text()
    assert '100% tests passed' in log
    names = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', log)
    assert len(names) == count, (filename, len(names))
    tests[filename] = names
for name in ('Core-500.txt', 'Core-Sanitizers.txt'):
    assert '500 detune/filter operating points passed' in (out / name).read_text()
for target in ('SpaceInfinity_VST3', 'SpaceInfinity_Standalone'):
    assert 'Built target ' + target in args.build_log.read_text()
fx = read(root / 'docs/appearance/SPACESTACK_SOURCE.json')['dsp_sha256']
for name, digest in fx.items():
    assert sha(root / 'native-vst3/Source/SpaceStack' / name) == digest, name
proof = read(out / 'COMB-STATE-PARITY.json')
assert proof['active_presets'] == 300 and proof['comb_modes_in_installed_states'] == []
sources = ['Source/PluginProcessor.h', 'Source/PluginProcessor.cpp',
           'Source/ManualUnison.h', 'Source/CharacterFilters.h', 'Source/AnalogueCircuit.h',
           'Source/SampleBlend.h', 'Source/StudioProcessor.cpp', 'Source/FilterDisplay.h',
           'Tests/FourXVoiceCore.cpp', 'Tests/fixtures/LegacySamplePolish.h',
           'Tests/fixtures/LegacyCharacterFilters.h', 'Tests/SoundQualityAudit.cpp',
           'Tests/SoundAuditMeter.h', 'CMakeLists.txt']
products = [root / 'native-vst3/build-linux/SpaceInfinity_artefacts/Release' / p for p in
            ('VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so',
             'Standalone/SPACE INFINITY')]
peak = max(m['true_peak_4x'] for m in metrics)
report = {
    'date': '2026-12-06', 'base_commit': '76dc76c',
    'implemented_refinements': 12, 'instrument_processing_factor': 4,
    'sound_scenarios_passed': 500, 'core_operating_points_passed': 500,
    'freshness': 'All 500 audio scenarios rendered after rate and detune changes. '
                 'The final 200 diagnostics were rerendered after buffer-capacity/reset fixes. '
                 'The 300 factory renders at 48 kHz remain applicable: diffusion is '
                 'bit-exact at that rate against the frozen fixture and no installed '
                 'state selects a comb filter. Final native rechecks passed.',
    'maximum_measured_true_peak_4x': peak,
    'maximum_measured_dbtp_4x': 20 * math.log10(peak),
    'maximum_abs_factory_lufs_shift_from_2x': max(abs(r['lufs_change']) for r in read(out / 'LEVEL-CHANGES.json')),
    'host_parameter_records_preserved': 10532, 'native_regressions': tests,
    'original_spacestack_dsp_helpers_preserved': len(fx),
    'limitations': ['Not 500 implemented product changes or human listening approvals.',
                    'No matched Serum reference audio; no exact proprietary DSP parity claim.',
                    'Windows/FL Studio real-time CPU and host validation still pending.',
                    'Four-times instrument processing increases CPU cost; SpaceStack retains its own quality design.'],
    'distribution': 'Installer and public build remain held.',
    'source_sha256': {p: sha(root / 'native-vst3' / p) for p in sources},
    'artifacts_sha256': {str(p.relative_to(root)): sha(p) for p in products},
    'evidence_sha256': {p.name: sha(p) for p in out.iterdir() if p.is_file() and p.name != 'VALIDATION.json'},
}
(out / 'VALIDATION.json').write_text(json.dumps(report, indent=2) + '\n')
print(f'Validated: 500 audio scenarios, 500 core points, 10532 host records; max {20*math.log10(peak):.3f} dBTP.')
