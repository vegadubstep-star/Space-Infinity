# Actual Windows warp continuity / native dependencies result

2026-12-24. Run [51657254317](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51657254317),
commit `92fd51814d0ea24555e37c7b1625ca279236ce7d`, job 159677584577.
Artifact 17797924229, 156549411 bytes, verified downloaded SHA256
`91b4c4054a825c6253a1f652c1a746f8c2824ed0b90d827d3397e4cf26d68ba4`,
all ZIP CRCs good. Windows Server 2022 AMD64 Family 26 Model 2
Stepping 1 AuthenticAMD reported by artifact. Native processor and
explicit narrow research successful; ordinary full CTest/factory skipped
as intended, not a release candidate. Prior full 108/108 and 119/119
unchanged factory results remain separate.

All 52 stress parity records passed expected equality or inequality,
336 stationary PCM pairs exact, zero callback new/delete, actual full
16 taps each oscillator, 24 active including 16 releases. 2250 callbacks
per pass per scenario, 4500 per mode/scenario. Every native case/mode
also exercised 6,769,664 full16 mirror and PWM calls at 48k and 13,539,328
each at 96k in separate counts; scalar 0. D scenario44 shared 288000/576000
frames with 6769664/13539328 prepared note visits, case47 correctly
fallback zero. S moving cases exactly 562 starts and completions each
oscillator, 96/192 internal samples each native ramp (384/768 for 4x);
held zero, actual reported latency 109/157 native and 115/163 full4x.

## Actual automation click hypothesis

S/C delayed edit adjacent PCM step RMS and p99 ratios at actual reported
host latency: native 48k moving44 .28179/.33156, case47 .28223/.33250;
96k case44 .23447/.30050, case47 .23512/.30239. All four met the predeclared
research criterion; whole max ratios .566–.590, interior p99.9 .995–.999,
RMS and mono shifts -0.0805 to -0.0810dB, stereo correlation delta
about -.000038, upper band shifts -.061 to -.086dB. Within +/-24 edit
window p99 ratios .887–.961 (smaller improvements).
Full original 4x only .95594/.97000 at 48k and .77929/.87071 at 96k;
both FAIL the predeclared targeted criterion although whole max
.861/.755 and near-edit p99 .894/.891 improved. No claim of subjective
or arbitrary automation proof, edits intentionally slewed by 2ms.
Reported latency includes output safety buffering/decimator, not proof
a single sample captures the whole shaped transient. No production switch.

## Actual callback

Pooled raw traces linear percentile, 2.66667ms deadline, C baseline, D
independent partial dependency, S independent global warp slew.
Native 48k case44 C/D/S mean 1.81129/1.65696/1.79532 ms, p99.9
2.65150/1.93166/3.30216, misses 4/1/13. Held46 means
1.64344/1.61406/1.64560, p99.9 3.47933/1.90661/2.56754, misses 10/0/4;
case47 unsupported mix means 1.79073/1.77823/1.82529, misses 1/10/13.
48k D case44 mean 8.52% lower; held/fallback variation is not evidence
of sharing. Native 96k case44 C/D/S means 3.62011/3.39034/3.56842,
p99.9 6.72079/6.08052/6.89488, misses 4316/4316/4317; held46
3.27489/3.28819/3.31440, all4316 misses; case47 3.61118/3.56334/3.55579,
4316/4317/4316. Every full24/16 no-MIDI callback missed at 96k in
every mode/scenario (4222 pooled). Full4x 48k moving C/S mean
8.20342/8.09061, all4500 missed; 96k moving 16.65473/16.65225, all4500.
No causal scheduler explanation from raw cycles. Not release timing.

See archived actual report, 52 callback/metrics/parity rows, 104 trace
groups, 52 pooled stats, 143 matched miss groups, 26 route coverage,
260 step distribution records, 336 stationary pairs and 6 criteria.
Full raw artifact independently verified, detailed PCM not in repo.
Native scan/FM/nonlinear failures and full-rate CPU deficit remain.
