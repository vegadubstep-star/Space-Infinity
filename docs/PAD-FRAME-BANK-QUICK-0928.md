# Exact full-rate pad frame bank (quick candidate)

Prior real pad quick 4x results: docs/pad-stack-quick-51874760196/NOTES.md.
All full-overlap deadlines missed in both prior baseline and optimized route;
table work alone is insufficient. This CI-only research is explicitly enabled
by both [qa-pad-stack-quick] and [qa-pad-frame-bank]. Production sources and
normal release tests unchanged; no package, beta or subjective assurance.

Mode3 previous exact combined table + note dependency candidate. Mode7 adds
a callback-local fused source-to-main-filter boundary. Complete contiguous
8-note groups use aligned independent signature pre-filter DC, onepole and
double SVF states with exact prepared coefficients. Warmth and input drive
use original tanh, no approximation. Original raw source/tap phases, filter
resonance/secondary/DC, residual drive, colour, VCA, onset, post stage, ordered
sum and tail finish retained. State ownership by slot and age; scalar partial
group restores state; entire renderBlock synchronizes; new generation never
inherits old state. No extra delay, blocking worker, allocation, rate, tap,
tail or FX cut. Runtime AVX2 guard through original batchPost. Count complete
8-note groups separately. Local test uses actual original classes, dedicated
AVX2 translation unit, continuous 60 configurations at 176.4/192/384k internal
rate, modes 0–4, varied warmth/drive, coefficients and masks; 2,304,000 exact
output components, 195060 complete groups, 743520 scalar visits, 12120 owner
changes. Local standalone test and source available. No MSVC whole-processor
compile or callback result yet.

Native quick scoped same-binary 3/7/7/3 and separate count7. Same six full
16x2 real factory pad cases, same explicit unison/detune overrides, dry/wet,
prior input/host float/PCM hashes mandatory plus within-run parity. Report
all p50/p95/p99/p99.9/max/slack/misses, actual full 24/16 no-MIDI and zero
tracked allocations. Require actual bank selection, not merely successful
compile. 3.2s truncated tail, no complete beta matrix, full factory or
installer checks; only an elimination trial. Larger source/control/downstream
architecture and verified selective source rate analysis remain necessary.
