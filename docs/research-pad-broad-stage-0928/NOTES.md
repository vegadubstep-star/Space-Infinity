# Pad source-rate island and broader state bank, standalone research

Local GCC C++17 -O3 -mavx2 -ffp-contract=off; original source/circuit headers,
a small local FFT shim, synthetic custom/shape38 slice, 24 separately seeded
notes, independently advanced 16 taps per oscillator, original canonical 4x
phase for both source rates, .45s render (not full long release). 18 cases
across 44.1/48/96k hosts. 2x source reconstruction 33 taps with guard .57–.91
host Nyquist and 16 internal samples delay; 1x 65-tap polyphase .43–.485 host
rate cutoff, 32 internal samples delay. Source/control ages aligned with original
4x filter, nonlinear and other note stages; exact original high-rate saw/pulse
fallback. Not a JUCE processor, no factory-input/PCM, real callback, DAW or
perceptual qualification. Never select quality under CPU pressure.

2x median saving 12.81% (6.20–23.97), worst common-band -64.82dB relative.
1x median 33.54% (14.45–41.45), worst -55.22dB. Broad persistent AoSoA stage
local paired 12 passes: 1 native source only median 30.42%; 2 exact bank +4x
19.53%; 3 both 47.72% (42.36–53.98); 6 rational tanh/wide4x 21.76%; 7 both
53.59% (35.61–59.09). 4,062,960 float components each of 2/3/6/7 exact to
same-source comparator. Exact stage 2/3 final numeric state also compared;
rational 6/7 state not separately compared. Rational tanh random [-4,4]
1M 45088 bit mismatches (max 5.96e-8); [-.3,.3] 1M exact: not generally exact.
Common-band source error worst -55.22dB custom, max abs .000197704, RMS delta
<=.000151dB, corr <=3.58e-5, max step increase4.82e-5; smooth family6 + saw
-101.84 to -107.05, 38/7 -97.05 to -102.04 only after filter.

Crucially, source guard test on real stationary bank frames 0..16, five pitch
points ±2 semitones across MIDI36..96 and three hosts, 1836 rows each:
illustrative -80dB raw source-domain limit for all adjacent-frame pairs at
all sampled pitch points: out of 288 pairs per family, 1x/2x wave4 0/0,
wave5 0/0, wave6 146/177, wave7 1/16, wave8 288/288, wave9 16/31.
Frame5/6 wave7 MIDI60 at48k -50.3/-60.5 dB despite some excellent post-filter
comparison. Neither blanket rate reduction nor filtering-away-bad-source
is a sound-quality guarantee. Need per-source motion and nonlinear bound,
latency/PDC, per-generation delay/drain, fallback, actual full processor
parity/quality and deadlines before production. No island enabled in current
native run. All results in CSV and reproducible code, not a release claim.
