# Exact 4x source time tiles — rejected local research

Based on the original physical/mip table and positive saw/pulse fixture, synthetic
24 independent notes, two oscillators, 16 taps each, 44.1/48/96 kHz host at 4x,
three motion settings and A=0/1/7 B=7. GCC 14.2 AVX2, 27 scenarios, 8 mirrored
passes per scenario. Reference and candidate share scan/LOD preparation outside
the timing; not actual full processor or factory presets, nor a Windows/DAW
benchmark. The local FFT shim is not JUCE. Each sweep compares exact float
components and recurrence phase state; CSV sample counts include both arms and
repetitions (1,456,164,864 component values per sweep, 216/216 exact rows).

* TimeTile: eight chronological samples vectorized while retaining the original
  sequential double phase recurrence. Median gain -14.83%, range -27.42 to
  -1.48%; all cases regress.
* CellCache: persistent per-tap first/delta with masked gather at index changes.
  Median -53.91%, range -90.12 to -36.75%; all regress.
* TimeTilePacked: guarded contiguous eight-float loads with exact fallback gather.
  Median -6.39%, range -21.15 to +11.80%; mostly regress.

No candidate promoted, no rate reduction, no actual callback or lifecycle proof.
This confirms that near-identical small source optimizations are not an evidence-
based response to the current observed 84%+ full-callback deficit at 96 kHz.

Reproduce from this folder, GCC AVX2 machine:
```sh
for src in bench cellbench packedbench; do
  g++ -std=c++17 -O3 -mavx2 -ffp-contract=off -I. "$src.cpp" AdjacentTable16.cpp PositiveSaw.cpp PositivePulse.cpp NativeEdgeAvx2.cpp -o "$src"
  ./"$src" > "$src.replay.csv"
done
```
