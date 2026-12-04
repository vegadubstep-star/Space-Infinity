"""Produce a complete control inventory and compare original host metadata."""
import argparse, collections, csv, gzip, hashlib, json
from pathlib import Path
parser = argparse.ArgumentParser()
parser.add_argument('inventory', type=Path)
parser.add_argument('baseline', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
audit = json.loads(args.inventory.read_text())
baseline = json.loads(args.baseline.read_text())
original_fields = ('id', 'name', 'type', 'minimum', 'maximum', 'host_default', 'init_value', 'choices')
current = audit['parameters']
previous = baseline['parameters']
assert len(current) == len(previous) == 10532
for before, after in zip(previous, current):
    for key in original_fields:
        assert before.get(key) == after.get(key), (after['id'], key)
    assert after['ui_drag_logical_pixels'] in (240, 280, 300, 350)
    assert after['fine_drag_multiplier'] == 10
    assert after['minimum'] <= after['host_default'] <= after['maximum']
    after['audit_scope'] = 'mathematical profile; not individual listening approval'
    after['main_amp_edit_max_seconds'] = 1 if after['id'] in ('attack', 'release') else None
    after['legacy_host_range_preserved'] = True
    after['coarse_drag_axis'] = 'vertical rotary / native horizontal slider'
args.output.mkdir(parents=True, exist_ok=True)
with gzip.GzipFile(filename=str(args.output / 'PARAMETER_AUDIT.json.gz'), mode='wb', mtime=0) as output:
    output.write((json.dumps(audit, indent=2) + '\n').encode())
fields = ('id', 'name', 'type', 'minimum', 'maximum', 'host_default', 'init_value', 'ui_response', 'ui_drag_logical_pixels', 'fine_drag_multiplier', 'ui_midpoint_value', 'native_milliseconds', 'main_amp_edit_max_seconds', 'audit_scope')
with (args.output / 'PARAMETER_AUDIT.csv').open('w', newline='') as output:
    writer = csv.DictWriter(output, fields, extrasaction='ignore', lineterminator='\n')
    writer.writeheader()
    writer.writerows(current)
report = {
    'parameter_count': len(current),
    'same_ids_order_defaults_ranges_choices_and_init': True,
    'response_families': dict(collections.Counter(row['ui_response'] for row in current)),
    'scope': 'All host parameter metadata, including inactive legacy controls, switches and repeated FX slots; not a hands-on or subjective audit of every sound.',
    'baseline_sha256': hashlib.sha256(args.baseline.read_bytes()).hexdigest(),
    'inventory_sha256': hashlib.sha256(args.inventory.read_bytes()).hexdigest(),
    'main_amp_legacy_exception': 'Existing x3 times and automation recalled unchanged; newly edited main attack/release limited to one actual second.',
    'embedded_fx': 'Custom unit formatters also supply their physical unit to the runtime profile; inventory derives units from parameter metadata.'
}
(args.output / 'PARAMETER_COMPATIBILITY.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
