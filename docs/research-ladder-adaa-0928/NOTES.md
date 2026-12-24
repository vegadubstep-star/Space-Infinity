# Isolated nonlinear ladder source-reference experiment (not integrated)
Original AnalogueCircuit.h at exact commit 565fcb6dc7e6e15a48f4d9216d7bcc70b096dc77
blob b0601740371ff07138e0857f21ccda6a9d0d616f. Test actual user-owned
AnalogueLadder processPrepared against independent mathematical first
order antiderivative tanh inside the implicit loop, with and without
linear gain/delay compensation. The ordinary variant replaces transfer
tanh(z) by the logcosh divided difference from previous solved input,
using local second-order series near coincidence. The compensated
variant adds (z-zPrevious)/2 to preserve the small-signal local linear
part; may exceed original saturation bound, so monotonically expand
bracket. Same original four trapezoidal stages and coefficient
mapping, original input scaling and feedback. Independent test only;
no production code change, no claim of valid general ADAA feedback.
Fixed single and two sinusoidal numeric test inputs 881/1759/4999Hz
(second tone +173Hz), cutoff2.5/10k, resonance .2/.85,drive .75/2.5,
amplitude .9, base48k. Original at1/2/4/8x, 2 ADAA variants at 1x:
48 conditions x6=288 finite renders. All ADAA implicit residuals
<=1e-12 on fixtures, but this is no general stability proof. No rate
cost timed; CSV mean_ms=-1 is placeholder. No actual musical output,
DAW, full-unison, dynamic filter or subjective playback.

Compare actual complex FFT common20Hz..20k to same original 8x
reference, exact coherent test and identical physical frequencies.
8x not ground truth; TPT frequency warping, phase and levels differ
with rate, so error not a pure alias metric. Single-tone nonharmonic
energy excludes coincident folds. Linear compensation does not
guarantee phase equivalence of the whole implicit feedback network.

Median/worst complex relative waveform error dB:
original 1x -30.30/-10.21; 2x -42.89/-23.09;
4x -56.89/-37.20; average ADAA -17.42/+1.46;
linear-compensated ADAA -23.73/-3.17.
Average ADAA fundamental max level error 1.362dB, common-band max
level 3.592dB; comp max fundamental 2.687dB, phase .632rad. Both
worse than original median reference error; average improved only
19/48 cases, compensated only4/48. Nonharmonic improved19/24 and18/24
single-tone cases respectively but average had a huge regression
near low baseline floor, and either can worsen true response.
Example 4999Hz cutoff10k resonance.85 drive2.5 single-tone 1/2/4/8x
nonharmonic -35.32/-61.77/-117.60/-158.27 dB; average -50.02,
comp -65.31 while fundamental gain relative to8x +.602/+1.378dB
and phase -.112/+.632rad. Even if fold energy improves, neither
preserves true complex response. Reject these tentative implicit
ADAA variants as a transparent 4x replacement. Investigate explicit
filter/oscillator rate islands and latency/state alignment separately
after measured architecture work. No new native job or adoption.
Archive source/CSV only, not raw technical vectors/binaries.
