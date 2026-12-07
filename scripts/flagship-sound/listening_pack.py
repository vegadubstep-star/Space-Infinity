"""Level-match native before/after previews without clipping or altering presets.

Usage: listening_pack.py OLD_RENDER_DIRECTORY NEW_RENDER_DIRECTORY OUTPUT
Directories contain collection-survey_1.json and the native Audition_ID.wav files.
"""
import argparse
import hashlib
import json
import math
import re
import wave
from pathlib import Path

import numpy as np


def convert(source, destination, gain_db):
    assert math.isfinite(gain_db)
    with wave.open(str(source), 'rb') as reader:
        assert reader.getsampwidth() == 3 and reader.getnchannels() == 2
        rate = reader.getframerate()
        octets = np.frombuffer(reader.readframes(reader.getnframes()), dtype=np.uint8).reshape(-1, 3)
    values = octets[:, 0].astype(np.int32) | (octets[:, 1].astype(np.int32) << 8) | (octets[:, 2].astype(np.int32) << 16)
    values = np.where(values & 0x800000, values - 0x1000000, values)
    scaled = np.rint(values.astype(np.float64) * 10 ** (gain_db / 20)).astype(np.int64)
    assert np.max(np.abs(scaled)) < (1 << 23) * .901, 'Level-matched clip exceeds reserved peak headroom'
    encoded = np.column_stack((scaled & 255, (scaled >> 8) & 255, (scaled >> 16) & 255)).astype(np.uint8)
    with wave.open(str(destination), 'wb') as writer:
        writer.setparams((2, 3, rate, 0, 'NONE', 'not compressed'))
        writer.writeframes(encoded.tobytes())
    return dict(gain_db=gain_db, sample_rate=rate,
                input_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                output_sha256=hashlib.sha256(destination.read_bytes()).hexdigest())


def build(old, new, out):
    before = {r['id']: r for r in json.loads((old / 'collection-survey_1.json').read_text())}
    after = {r['id']: r for r in json.loads((new / 'collection-survey_1.json').read_text())}
    assert before.keys() == after.keys() and before
    out.mkdir(parents=True, exist_ok=True)
    evidence = []
    for index in sorted(before):
        a, b = before[index], after[index]
        assert a['passed'] and b['passed'] and a['name'] == b['name']
        pairs = [(old, a, 'Original'), (new, b, 'Refined')]
        assert all(math.isfinite(r['metrics']['normal'][key]) for _, r, _ in pairs for key in ('lufs', 'true_peak_4x'))
        target = min([-23.] + [r['metrics']['normal']['lufs'] + 20 * math.log10(.89 / max(1.e-12, r['metrics']['normal']['true_peak_4x'])) for _, r, _ in pairs])
        row = dict(id=index, name=a['name'], target_lufs=target, versions={})
        name = re.sub(r'[^A-Za-z0-9]+', '_', a['name']).strip('_')
        for folder, render, version in pairs:
            output = out / f'A{index:03d}_{name}_{version}.wav'
            record = convert(folder / f'Audition_{index}.wav', output, target - render['metrics']['normal']['lufs'])
            record['file'] = output.name
            record['native_render_lufs'] = render['metrics']['normal']['lufs']
            row['versions'][version] = record
        evidence.append(row)
    (out / 'LEVEL_MATCH.json').write_text(json.dumps(evidence, indent=2) + '\n')
    (out / 'README.md').write_text(
        '# Level-matched sound review\n\n'
        'Compare Original and Refined at the same monitoring volume. Clips use the same '
        'reference notes and are matched to a common measured LUFS level, with at least '
        '1 dB of predicted reconstructed-peak headroom. This clip adjustment does not '
        'change the saved presets. Free oscillator phases can vary between renders.\n\n'
        'Listen for bass weight, attacks, midrange clarity, loop joins, stereo/mono '
        'balance and release quality. Record a keep/change decision and any reproducible '
        'defect. These previews do not constitute completed human listening approval. '
        'Use the synth in your DAW for OPEN sweeps and your own MIDI performances.\n\n'
        '| ID | Sound | Matched level |\n| --- | --- | ---: |\n' +
        ''.join(f"| A{r['id']:03d} | {r['name']} | {r['target_lufs']:.2f} LUFS |\n" for r in evidence))
    print(f'Prepared {len(evidence)} matched pairs; source/output hashes and gains recorded.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    for key in ('old', 'new', 'output'):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    build(args.old, args.new, args.output)
