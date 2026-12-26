# Selective source-rate island — local research, 26 Dec 2026

Standalone GCC C++17 -O3 -mavx2 -ffp-contract=off, 24 independently seeded notes, both 16-tap oscillators throughout, staggered eight-note chord cohorts at 0/.12/.24 s, 0.46 s attack and 3.2 s release (render .65 s; it does not measure entire release completion), static, .6 Hz and 17 Hz detune and moving cutoff. No DAW, FX, MIDI/state automation, real factory playback, host callback timing or production latency/quality qualification. This is NOT a beta.

Actual 4x legacy positive saw/pulse is reference, with original filter state at 4x. 2x source arm computes half of waveform calls (plus bounded alignment drain) and symmetric 33-tap interpolation/compensation with 16 internal sample latency, equivalent to 4 host samples. For the original triangular step smoothing, lower-rate compensation target is 2*sinc(q)^2/sinc(2q)^2; for the new integrated cubic spline it is 2*sinc(q)^2/sinc(2q)^4. FIR grid [0,.15] and [.35,.5] relative to 4x rate, exact DC gain 2 and Nyquist zero constraints. Actual constants retained in source; design_fir.py reproduces least-squares fit (small solver-dependent last digits). Original StepTable route uses matched sample-time smoothing and narrower support. Compact spline needs strictly positive bounded phase steps and no edge overlap. The test fixture does not prove arbitrary automation or fallback. Neither lower-rate route is bit-exact: this is controlled selective-oversampling research.

Corrected fixture renders source through delay-drain; do NOT use earlier preliminary uncorrected end-window results. Run:
```
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off island.cpp PositiveSaw.cpp PositivePulse.cpp NativeEdgeAvx2.cpp -o island
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off pad_stage.cpp PositiveSaw.cpp PositivePulse.cpp NativeEdgeAvx2.cpp -o pad_stage
for rate in 44100 48000 96000; do
  for cfg in "1 0 0 2600" "4 0 1 4200" "1 1 1 3300" "4 1 0 2600" "1 2 1 4200" "4 2 1 3300"; do
    read mode motion shape fc <<< "$cfg"
    ./island "$rate" "$mode" "$motion" "$shape" 6 "$fc" .65
  done
done > grid-corrected.csv
for rate in 44100 48000 96000; do
  for cfg in "0 0 0 .045 .35 2600" "0 1 1 .045 .35 3300" "0 2 1 .045 .35 4200" "4 1 1 .045 .35 4200" "0 2 1 .24 .65 4200"; do
    ./pad_stage "$rate" $cfg
  done
done > stage-grid.log
python metrics.py
```
Pad-stage argv order is rate/filter/motion/shape/drive/signature/cutoff, .65 s fixed. Broad fixture adds separate source histories, original SignatureVoice oscillator/preFilter/resonance/postVCA, MusicalDrive input, actual colourPair/memory VCA, actual mode0 onepole/mode4 SVF stereo, independent synthetic 4x sub/noise. No rate reduction for nonlinear filter/colour or other stages. Route 0 scalar 4x; 1 exact 4x bank; 2 compensated 2x original positive oscillator; 3 spline 2x. Source-only route numbers differ: 0 ref, 1 exact bank, 2 StepTable, 3 compensated, 4 spline. Explicit exact output and final state checks for 4x banks passed. Both grids have mirrored pairs, metrics computed independently from age-aligned floats with scipy Kaiser resample_poly, not actual plugin decimation. Analysis error floor -6000 dB is a numeric sentinel for exact zero, not measured dynamic range.

Actual corrected 18 source-only cases (72 candidate rows): median per-case savings 4x bank 21.73%, StepTable 16.19%, compensated 52.39%, spline 44.60%; worst common-band relative RMS errors -88.65/-78.57/-97.18 dB for the three lower-rate routes. 15 broader stage cases (45 candidate rows): bank median 2.08% (some regression), compensated 14.43%, spline 20.25%. Spline broad gains 5.83–24.18%, worst relative RMS -80.18 dB, peak abs difference 4.025e-5, RMS delta <=.000376 dB, mono RMS delta <=.000369 dB, correlation delta <=1.377e-6, max step increase 5.651e-6. Compensated broad worst -69.40 dB, max abs 1.030e-4, step increase 4.748e-5. These are local synthetic results, not an audible equivalence guarantee or release gate. Broader stages dominate: 20% isolated gain is not sufficient proof of full callback 39.5% deficit.

Actual authored factory recipe TSV has 26 pad/air/choir/drone entries, no entirely plain dual-saw/pulse unwarped pair under the narrow route; recipe not guaranteed final preset state. Do not revoice or simplify patches to qualify. Need independent per-oscillator eligibility and exact original high-rate fallback for unsupported table/warp/FM/etc, with equal age, same fixed latency, and complete previous control trajectory, generation/steal/retirement handling, then actual whole-processor pads and wider regression. Advance canonical phases each internal frame (odd frames cheap, even evaluate using precisely paired phase increments), delay source-dependent controls and sub/noise consistently; no dynamic rate switching by CPU pressure. Validate real preset selection and rate-island transitions before any release. Production remains 4x; no paid or duplicate job.
