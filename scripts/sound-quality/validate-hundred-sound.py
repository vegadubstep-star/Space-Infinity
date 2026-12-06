"""Freeze measurable sound-refinement evidence; counts frames separately from features."""
import argparse
import gzip
import hashlib
import json
import math
import re
import subprocess
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('inventory', type=Path)
p.add_argument('build_log', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = root / 'docs/hundred-sound'
def read(path):
    return json.loads(path.read_text())
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

rows = json.loads(gzip.decompress((out / 'SCENARIOS.json.gz').read_bytes()))
assert [r['id'] for r in rows] == list(range(1, 501))
assert all(r['passed'] and not r['failures'] for r in rows)
bank = [r for r in rows if r['group'] == 'factory preset']
assert len(bank) == 300
assert {r['metrics']['key'] for r in bank} == set(read(root / 'native-vst3/Presets/Installed094.json')['settings'])
metrics = [m for r in rows for m in
           ([r['metrics']['normal'], r['metrics']['stress']]
            if r['group'] == 'factory preset' else [r['metrics']])]
assert all(m['finite'] and math.isfinite(m['true_peak_4x']) and m['rms'] > 1.e-6
           and m['peak'] <= 1.00001 and m['true_peak_4x'] <= 1.002 for m in metrics)
frames = read(out / 'FRAME-REVISIONS.json')
assert len(frames) == 102
for wave in range(4, 10):
    family = [r for r in frames if r['wave'] == wave]
    assert {r['frame'] for r in family} == set(range(17))
    assert len({r['sha256'] for r in family}) == 17
    assert all(r['rms_difference_from_legacy'] > .01 and abs(r['mean']) < 1.e-5
               and r['peak'] <= 1.00001 for r in family)
base = json.loads(gzip.decompress((root / 'docs/control-response/PARAMETER_AUDIT.json.gz').read_bytes()))['parameters']
current = read(a.inventory)['parameters']
assert len(base) == len(current) == 10532
for x, y in zip(base, current):
    for key in ('id', 'name', 'type', 'minimum', 'maximum', 'host_default', 'init_value', 'choices'):
        assert x.get(key) == y.get(key), (y['id'], key)
log = (out / 'Native-Regressions.txt').read_text()
assert '100% tests passed' in log and 'out of 38' in log
tests = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', log)
assert len(tests) == 38
plan = read(out / 'LEVEL-PLAN.json')
parity = read(out / 'SOURCE-PARITY.json')
assert len(plan) == parity['changed_presets'] == 7
assert parity['all_other_audio_parameters_and_embedded_assets_preserved']
by_key = {r['metrics']['key']: r for r in bank}
for key, change in plan.items():
    assert abs(by_key[key]['metrics']['reference_gain_db'] - change['new_gain_db']) < 1.e-4
gain_log = (out / 'Gain-Regressions.txt').read_text()
assert '100% tests passed' in gain_log and 'out of 4' in gain_log
gain_tests = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', gain_log)
assert set(gain_tests) == {'SpaceInfinityInstalledBank', 'SpaceInfinityHeritageBank',
                           'SpaceInfinityLushBank', 'SpaceInfinityPresetManagement'}
qa_log = (out / 'QA-Regressions.txt').read_text()
assert '100% tests passed' in qa_log and 'out of 2' in qa_log
qa_tests = re.findall(r'Test\s+#\d+:\s+(SpaceInfinity\w+)\s+\.+\s+Passed', qa_log)
assert set(qa_tests) == {'SpaceInfinityStudioWorkflow', 'SpaceInfinityHardwareUI'}
grid_log = (out / 'Logo-Grid-Regressions.txt').read_text()
assert '100% tests passed' in grid_log and 'out of 1' in grid_log
contrast_log = (out / 'Logo-Contrast-Regressions.txt').read_text()
assert '100% tests passed' in contrast_log and 'out of 1' in contrast_log
win = json.loads(gzip.decompress((out / 'WINDOWS-PARAMETER-INVENTORY.json.gz').read_bytes()))['parameters']
assert len(win) == len(base)
for x, y in zip(base, win):
    for key in ('id', 'name', 'type', 'minimum', 'maximum', 'host_default', 'init_value', 'choices'):
        assert x.get(key) == y.get(key), ('Windows', y['id'], key)
windows_report = read(out / 'WINDOWS-VALIDATION.json')
final_windows = windows_report['final']
assert final_windows['job_conclusion'] == 'success'
assert final_windows['native_affected_passed'] == final_windows['native_affected_total'] == 6
assert final_windows['package_job'] == final_windows['installer_zip_job'] == 'skipped'
assert final_windows['production_source_identical_to_full_initial_engine_suite']
subprocess.run(['git', 'diff', '--exit-code', '064ff0f', '--', 'native-vst3/Source'],
               cwd=root, check=True, stdout=subprocess.DEVNULL)
windows_log = (out / 'Native-Windows-Final.txt').read_text()
assert '100% tests passed' in windows_log and 'out of 6' in windows_log
captures = read(out / 'WINDOWS-CAPTURE-MANIFEST.json')
assert len(captures) == len({c['file'] for c in captures}) == 16
for kind in ('Native', 'Reference'):
    selected = [c for c in captures if c['kind'] == kind]
    assert {(c['engine'], c['scale_percent']) for c in selected} == {
        (engine, scale) for engine in ('Software Renderer', 'Direct2D') for scale in (100, 125, 150, 200)}
    for c in selected:
        factor = c['scale_percent'] / 100 if kind == 'Native' else 1
        assert abs(c['size'][0] - 1000 * factor) <= 2
        assert abs(c['size'][1] - 678 * factor) <= 2
probe = (out / 'Waveform-Quality.txt').read_text()
assert 'Warp checks passed: improved 25 / 26 eligible' in probe
assert 'Waveform/scan scenarios 150; alias comparisons 42;' in probe
assert 'Inactive sub envelope difference 0;' in probe
assert len(re.findall(r'WT 2 flexible LFO mode [01] block64/257 maximum error 0;', probe)) == 2
assert 'Custom table alias comparisons 9;' in probe
sanitized = (out / 'Sanitized-Core.txt').read_text()
assert 'Nine stereo cloud operating points passed' in sanitized
assert '-> 0;' in sanitized and 'ERROR:' not in sanitized and 'runtime error:' not in sanitized
for target in ('SpaceInfinity_VST3', 'SpaceInfinity_Standalone'):
    assert 'Built target ' + target in a.build_log.read_text()
fx = read(root / 'docs/appearance/SPACESTACK_SOURCE.json')['dsp_sha256']
for name, digest in fx.items():
    assert sha(root / 'native-vst3/Source/SpaceStack' / name) == digest, name
sources = ['Source/PluginProcessor.h', 'Source/PluginProcessor.cpp', 'Source/PluginEditor.cpp',
           'Source/PhysicalWaveBank.h', 'Source/AnalogueCircuit.h', 'Source/ExtendedEngine.h',
           'Source/SampleRead.h', 'Source/SampleBlend.h', 'Tests/AnalogueWaveProbe.cpp',
           'Tests/SoundRefinementCore.cpp', 'Tests/SoundQualityAudit.cpp', 'Tests/Smoke.cpp',
           'Tests/RefinementChecks.h', 'Tests/LogoCaptureChecks.h', 'CMakeLists.txt']
products = [root / 'native-vst3/build-linux/SpaceInfinity_artefacts/Release' / path for path in
            ('VST3/SPACE INFINITY.vst3/Contents/x86_64-linux/SPACE INFINITY.so', 'Standalone/SPACE INFINITY')]
peak = max(m['true_peak_4x'] for m in metrics)
report = {
    'date': '2026-12-06', 'base_commit': '279b6a2',
    'revised_waveform_frames': 102, 'authored_waveform_families': 6,
    'other_engine_refinements': 13,
    'counting_scope': '102 distinct waveform frame revisions; not 102 independent features. Tests are not implementation changes.',
    'instrument_processing_factor': 4, 'sound_scenarios_passed': 500,
    'installed_factory_presets_checked': 300,
    'waveform_scan_cases': 150, 'generated_alias_comparisons': 42,
    'custom_alias_comparisons': 9, 'rendered_warp_cases': 27,
    'warp_eligible_improved': 25, 'warp_eligible_total': 26,
    'native_regressions_passed': tests, 'host_parameter_records_preserved': 10532,
    'native_engine_suite_commit': '064ff0f62ddffb2509da24d801355f913e46e045',
    'static_preset_level_corrections': len(plan), 'gain_follow_up_regressions': gain_tests,
    'test_harness_follow_up_regressions': qa_tests,
    'windows_host_parameter_records_preserved': len(win),
    'windows_affected_follow_up_passed': 6, 'windows_final_run_id': final_windows['run_id'],
    'windows_full_suite_follow_up_scope': 'Initial36/38 plus final6/6 affected checks; no fresh full-suite claim.',
    'windows_native_logo_captures': final_windows['native_logo_captures_verified'],
    'original_suite_dsp_hashes_preserved': len(fx),
    'maximum_measured_true_peak_4x': peak, 'maximum_measured_dbtp_4x': 20 * math.log10(peak),
    'freshness': 'All 500 scenarios rendered using this pass; changed preset gains require replacement renders.',
    'limitations': ['No matched Serum reference audio or subjective best-sound certification.',
                    'Actual FL Studio real-time CPU, automation and recall still require host testing.',
                    'Fixture alias reductions do not imply alias-free FM or nonlinear processing.',
                    '102 frame revisions are not 100 independent product features.',
                    'Heavy 4x unison exceeds the 128-sample callback budget in the shared Linux diagnostic.'],
    'distribution': 'Installer, ZIP and public delivery remain held.',
    'source_sha256': {path: sha(root / 'native-vst3' / path) for path in sources},
    'artifacts_sha256': {str(path.relative_to(root)): sha(path) for path in products},
    'evidence_sha256': {path.name: sha(path) for path in out.iterdir()
                        if path.is_file() and path.name != 'VALIDATION.json'},
}
(out / 'VALIDATION.json').write_text(json.dumps(report, indent=2) + '\n')
print(f'Validated: 102 revised frames, 500 sound scenarios, 38 native regressions; max {20*math.log10(peak):.3f} dBTP.')
