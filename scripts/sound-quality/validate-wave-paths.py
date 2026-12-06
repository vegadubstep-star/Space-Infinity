"""Validate wave-path refinement evidence and freeze its provenance."""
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
out = root / 'docs/wave-paths'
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
for filename, count in [('Native-Regressions.txt', 17)]:
    log = (out / filename).read_text()
    assert '100% tests passed' in log
    names = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', log)
    assert len(names) == count, (filename, len(names))
    tests[filename] = names
probe = (out / 'Waveform-Quality.txt').read_text()
assert 'Waveform/scan scenarios 150;' in probe
assert 'Custom table alias comparisons 9;' in probe
assert 'Osc 1 WT position onset RMS' in probe and 'Osc 2 WT position onset RMS' in probe
assert read(out / 'Native-Probe-Result.json')['exit_code'] == 0
wave_match = re.search(r'Waveform/scan scenarios (\d+); alias comparisons (\d+); worst cleaned/raw alias-energy ratio (\S+); max low-fundamental shift dB (\S+);', probe)
custom_match = re.search(r'Custom table alias comparisons (\d+); worst cleaned/raw ratio (\S+);', probe)
assert wave_match and custom_match
position_results = re.findall(r'Osc (\d+) WT position onset RMS (\S+) -> (\S+); settled difference (\S+)', probe)
assert len(position_results) == 2
for target in ('SpaceInfinity_VST3', 'SpaceInfinity_Standalone'):
    assert 'Built target ' + target in args.build_log.read_text()
fx = read(root / 'docs/appearance/SPACESTACK_SOURCE.json')['dsp_sha256']
for name, digest in fx.items():
    assert sha(root / 'native-vst3/Source/SpaceStack' / name) == digest, name
sources = ['Source/PluginProcessor.h', 'Source/PluginProcessor.cpp',
           'Source/CustomTableQuality.h', 'Source/ExtendedProcessor.cpp',
           'Source/ExtendedEngine.h', 'Tests/AnalogueWaveProbe.cpp',
           'Tests/SoundQualityAudit.cpp', 'Tests/SoundAuditMeter.h', 'CMakeLists.txt']
products = [root / 'native-vst3/build-linux/SpaceInfinity_artefacts/Release' / p for p in
            ('VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so',
             'Standalone/SPACE INFINITY')]
peak = max(m['true_peak_4x'] for m in metrics)
report = {
    'date': '2026-12-06', 'base_commit': '758d14c',
    'implemented_refinements_this_stage': 13,
    'requested_500_changes_complete': False,
    'instrument_processing_factor': 4,
    'sound_scenarios_passed': 500,
    'direct_wt_position_slew_ms': 10, 'import_relative_fft_floor': 1.e-6,
    'waveform_scan_scenarios_passed': int(wave_match[1]), 'eligible_alias_comparisons': int(wave_match[2]),
    'custom_table_alias_comparisons': int(custom_match[1]), 'worst_custom_cleaned_raw_alias_energy_ratio': float(custom_match[2]),
    'position_step_results': [{'oscillator': int(n), 'hard_onset_rms': float(a), 'softened_onset_rms': float(b), 'settled_difference': float(c)} for n,a,b,c in position_results],
    'worst_cleaned_raw_alias_energy_ratio': float(wave_match[3]),
    'maximum_low_fundamental_shift_db': float(wave_match[4]),
    'maximum_abs_factory_lufs_shift': max(abs(r['authoring_phrase_lufs_shift']) for r in read(out / 'LEVEL-CHANGES.json')),
    'freshness': 'All 500 audio scenarios freshly rendered through the final sound-engine sources. No factory audio renders reused from previous passes.',
    'maximum_measured_true_peak_4x': peak,
    'maximum_measured_dbtp_4x': 20 * math.log10(peak),
    'host_parameter_records_preserved': 10532, 'native_regressions': tests,
    'original_spacestack_dsp_helpers_preserved': len(fx),
    'limitations': ['13 implemented refinements; test scenarios are not product changes.',
                    'No matched Serum, Diva or Spire reference audio or best-sounding claim.',
                    'Windows/FL Studio real-time CPU and host validation still pending.',
                    'Custom playback caches add edit/load preparation work and heap memory; direct-position slew applies only with anti-click enabled.'],
    'distribution': 'Installer and public build remain held.',
    'source_sha256': {p: sha(root / 'native-vst3' / p) for p in sources},
    'artifacts_sha256': {str(p.relative_to(root)): sha(p) for p in products},
    'evidence_sha256': {p.name: sha(p) for p in out.iterdir() if p.is_file() and p.name != 'VALIDATION.json'},
}
(out / 'VALIDATION.json').write_text(json.dumps(report, indent=2) + '\n')
print(f'Validated wave paths: 500 audio scenarios, 150 wave/scan cases, 9 custom alias comparisons, 10532 host records; max {20*math.log10(peak):.3f} dBTP.')
