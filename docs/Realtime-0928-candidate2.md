# Diagnostic candidate 2 (2026-12-21) — not a release

Candidate 1 measured 574 cases on each native runner with the same 0.9.27 baseline.
Source: run https://github.com/vegadubstep-star/Space-Infinity/actions/runs/50912871482 .
Both artifact SHA256 checks matched GitHub. Windows 55/55 CTest, macOS 54/55;
both 119/119 factory native preset audits. macOS SamplerHybrid failed at
"No stock bank should be invented when the resource sidecar is absent."
InstalledBank creates exactly that sidecar beside the shared Smoke executable,
and was running concurrently. Serialize the sidecar-writing test against all
other native tests; preserve every original assertion and rerun to confirm.

## Actual callback results, candidate 1 is rejected for delivery

| Native runner | median paired p99 improvement (all scenarios) | baseline/candidate missed deadlines | 8-note 16x2 overlap median p99/deadline |
|---|---:|---:|---:|
| Windows 2022 | -1.1% | 19,182 / 20,505 of 78,580 | 3.151 / 4.525 |
| macOS 15 | +0.1% | 6,796 / 8,192 of 78,580 | 1.713 / 2.368 |

Held 8-note 16x2 high detune median paired p99 improvement: Windows -1.4%,
macOS +0.9%. No evidence that static detune itself is the dominant cost.
Overlap is markedly worse with audible release-pressure truncation disabled
in candidate 1, but the compared audio now has extra sustained tail energy
(e.g. Mac saw 8-note overlap RMS +2.498 dB). Reducing those tails to reclaim
speed would violate the brief. Full-tails-on-both-sides comparison is required.
Worst candidate p99/deadline across all rows: Windows 9.725x, macOS 5.291x;
extreme 96 kHz 64-buffer/8-note long-release wavetable cases still overload.
No claim that candidate is competitive or glitch-free.

Mac non-periodic test sample loop peak adjacent output step decreased from
0.0970314 to 0.00455604 forward (95.3% reduction) and 0.0966267 to
0.004556 reverse while RMS changed <0.01 dB; this is a synthetic loop result,
not generalized click-free playback. One-shot maximum sample step was
slightly worse, and end/phase/seam treatment still needs more testing.
Static/automated held saw and wavetable listening renders had zero
level-matched sample difference on Mac; no dry warmth change yet. Their
correlation is near 1 in these particular deterministic test patches; do not
confuse preserved correlation with broad stereo quality.

## Candidate 2 changes to be tested

- Original ARM64 NEON two-tap phase, saw/pulse BLEP, sine/legacy triangle
  paths. Existing SSE2 implementation and scalar fallback intact; no change
  to unison count/oversampling. ARM execution parity test supplied; not yet
  run on this Linux workspace. Native Mac benchmark must justify retaining it.
- Shared frame pointers and interpolation values for common clean unwarped
  built-in table stacks, using the very same existing FFT mipmaps and tap
  weights, phase and mixing order. 200,000 randomized exact interpolation
  parity checks passed on GCC/x64; full native host parity still required.
- Remove render-time construction of parameter-ID strings for unison and
  distortion shapes (identical ID values/order).
- Serialize InstalledBank regression, because it creates temporary shared
  sidecar; no test expectation weakened.
- Expanded diagnostic covers two taps, 16 MIDI notes, max detune, FM, PWM/
  mirror, FX on, prolonged 12 second pad overlaps, note-level A/B/sub/noise/
  bypass/signature probes, p99.9 (max-equivalent on short cases), sampled
  active/released counts outside callback timing. Added 108 isolated dry tone
  output cases at A2–A5 and three rates/shapes across neutral digital clean,
  legacy raw and analogue-signature configurations; harmonic residual is
  descriptive and not proof of audible aliasing. Added production-policy and
  full-tail equal-policy cases. No tone adjustment until measured.
- Still needs a true component sampled profiler, allocation audit, GUI and
  multi-instance/long host playback, lock-free resource publication integration,
  and source sound-quality improvement. A standalone bounded single-reader
  snapshot prototype passed local stress (not integrated). No DAW or
  installable 0.9.28 package at this point.

The previous run was not overlapped by this new diagnostic. Both source
branches remain version 0.9.27 internally until all release gates pass.
