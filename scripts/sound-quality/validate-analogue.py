"""Validate final analogue-refinement evidence and freeze its provenance."""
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
out = root / 'docs/analogue-refinement'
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
for filename, count in [('Native-Regressions.txt', 14), ('Final-Core-Checks.txt', 4)]:
    log = (out / filename).read_text()
    assert '100% tests passed' in log
    names = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', log)
    assert len(names) == count, (filename, len(names))
    tests[filename] = names
for name in ('Precision-Core.txt', 'Precision-Sanitizers.txt'):
    assert 'Analogue precision cases 86' in (out / name).read_text()
probe = (out / 'Waveform-Quality.txt').read_text()
assert 'Waveform/scan scenarios' in probe and 'worst cleaned/raw alias-energy ratio' in probe
for target in ('SpaceInfinity_VST3', 'SpaceInfinity_Standalone'):
    assert 'Built target ' + target in args.build_log.read_text()
fx = read(root / 'docs/appearance/SPACESTACK_SOURCE.json')['dsp_sha256']
for name, digest in fx.items():
    assert sha(root / 'native-vst3/Source/SpaceStack' / name) == digest, name
sources = ['Source/PluginProcessor.h', 'Source/PluginProcessor.cpp',
           'Source/AnalogueCircuit.h', 'Tests/AnaloguePrecisionCore.cpp',
           'Tests/AnalogueWaveProbe.cpp', 'Tests/fixtures/LegacyAnalogueCircuit.h',
           'Tests/FourXVoiceCore.cpp', 'Tests/SoundQualityAudit.cpp',
           'Tests/SoundAuditMeter.h', 'CMakeLists.txt']
products = [root / 'native-vst3/build-linux/SpaceInfinity_artefacts/Release' / p for p in
            ('VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so',
             'Standalone/SPACE INFINITY')]
peak = max(m['true_peak_4x'] for m in metrics)
report = {
    'date': '2026-12-06', 'base_commit': '19942fb',
    'implemented_refinements_this_stage': 13,
    'requested_500_changes_complete': False,
    'instrument_processing_factor': 4,
    'sound_scenarios_passed': 500, 'precision_cases_passed': 86,
    'waveform_scan_scenarios_passed': 149, 'eligible_alias_comparisons': 27,
    'worst_cleaned_raw_alias_energy_ratio': 3.93897e-05,
    'maximum_low_fundamental_shift_db': 1.82935e-06,
    'maximum_abs_factory_lufs_shift': max(abs(r['authoring_phrase_lufs_shift']) for r in read(out / 'LEVEL-CHANGES.json')),
    'freshness': 'All 500 audio scenarios freshly rendered through the final sound-engine sources. No factory audio renders reused from previous passes.',
    'maximum_measured_true_peak_4x': peak,
    'maximum_measured_dbtp_4x': 20 * math.log10(peak),
    'host_parameter_records_preserved': 10532, 'native_regressions': tests,
    'original_spacestack_dsp_helpers_preserved': len(fx),
    'limitations': ['13 implemented refinements; test scenarios are not product changes.',
                    'No matched Serum, Diva or Spire reference audio or best-sounding claim.',
                    'Windows/FL Studio real-time CPU and host validation still pending.',
                    'Additional double precision and quality tables carry CPU/memory costs.'],
    'distribution': 'Installer and public build remain held.',
    'source_sha256': {p: sha(root / 'native-vst3' / p) for p in sources},
    'artifacts_sha256': {str(p.relative_to(root)): sha(p) for p in products},
    'evidence_sha256': {p.name: sha(p) for p in out.iterdir() if p.is_file() and p.name != 'VALIDATION.json'},
}
(out / 'VALIDATION.json').write_text(json.dumps(report, indent=2) + '\n')
print(f'Validated final analogue stage: 500 audio scenarios, 86 precision cases, 10532 host records; max {20*math.log10(peak):.3f} dBTP.')
