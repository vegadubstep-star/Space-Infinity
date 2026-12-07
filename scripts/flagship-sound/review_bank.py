"""Preserve the previous bank's level balance; correct measured outliers only.

The result is a candidate recipe file. Changed presets require native re-renders.
"""
import argparse
import gzip
import json
import math
from pathlib import Path


def review(recipes, previous, reports):
    before = {r['id']: r for r in previous}
    rows = {}
    for report in reports:
        for row in report:
            assert row['id'] not in rows, 'Repeated native audit ID'
            rows[row['id']] = row
    assert set(rows) == set(before) == set(range(1, len(recipes) + 1))
    assert len(recipes) == 400 and all(r['passed'] for r in rows.values())
    moves, measurements = [], []
    for index, recipe in enumerate(recipes, 1):
        row, old = rows[index], before[index]
        assert row['name'] == recipe['name'] == old['name']
        normal = row['metrics']['normal']
        scenes = [v for v in row['metrics'].values() if isinstance(v, dict) and 'peak' in v]
        peak = max(v['pre_safety_peak'] for v in scenes)
        overshoot = max(1., *(v['true_peak_4x'] / max(1.e-12, v['peak']) for v in scenes))
        difference = normal['lufs'] - old['metrics']['normal']['lufs']
        assert math.isfinite(difference) and peak > 0
        headroom = 20 * math.log10(.89 / (peak * overshoot))
        correction = min(-difference, headroom) if abs(difference) > 1. else 0.
        if peak * overshoot > .91:
            correction = min(correction, headroom)
        measurements.append(dict(id=index, name=recipe['name'], lufs_change=difference,
                                 max_pre_safety_peak=peak, reconstruction_ratio=overshoot))
        if abs(correction) < .01:
            continue
        values = recipe['settings']
        original = values.get('presetReferenceGain', 0.)
        wanted = max(-48., min(24., original + correction))
        remaining = correction - (wanted - original)
        trim = values.get('presetTrim', 0.) + remaining
        assert -36 <= trim <= 12
        values['presetReferenceGain'] = round(wanted, 5)
        if abs(remaining) > 1.e-8:
            values['presetTrim'] = round(trim, 5)
        moves.append(dict(id=index, name=recipe['name'], delta_db=correction,
                          reason='Restore previous reference loudness or reserve measured peak headroom'))
    return dict(presets=len(rows), level_adjustments=moves, measurements=measurements,
                policy='Preserve changes within 1 LU; retain .89 predicted reconstructed peak for measured outliers. Native re-render every edited state.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('recipes', type=Path)
    parser.add_argument('previous_audit', type=Path)
    parser.add_argument('reports', type=Path, nargs='+')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--recipes-output', type=Path, required=True)
    args = parser.parse_args()
    recipes = json.loads(args.recipes.read_text())
    raw = args.previous_audit.read_bytes()
    previous = json.loads(gzip.decompress(raw) if args.previous_audit.suffix == '.gz' else raw)
    result = review(recipes, previous, [json.loads(p.read_text()) for p in args.reports])
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    args.recipes_output.write_text(json.dumps(recipes, indent=2) + '\n')
    print(f"Reviewed {result['presets']} sounds; {len(result['level_adjustments'])} level outliers require native rechecks.")
