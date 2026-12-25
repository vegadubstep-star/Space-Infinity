# Actual lifecycle and reference run, 25 Dec 2026

Research-only run [51743352107](https://github.com/vegadubstep-star/Space-Infinity/actions/runs/51743352107), job 159959223150, exact commit 29d7f2cc35265f2e92ed715a3f2329c2eb33dd9e. Windows Server 2022 AMD64 family26 model2 stepping1. Native compile and selected QA completed. Artifact 17834510187, 290637900 bytes SHA256 6119119814d39f8ff0906700dd11eb060e7a3548cb7b629a0aa08bd79a8c0546, 383 ZIP entries CRC pass. Independently checked 126 exact 24-bit PCM hashes, 36 repeated pairs, 252 groups and 283500 timed callbacks. Separate 121500 count callbacks. 14 existing J renders exact prior digests. Raw data in artifact, summaries and native logs here.

B/J/J/B both 48k128 and 96k256; time budget 2.66667 ms. Nine six-second cases, full 16x2, 24 peak including release; original seven cases final24/16 and 2111 no-MIDI full overlap per pass. New56/57 all notes off at3s, final0, 200 starts / 176 steals /24 retirements per oscillator, 6400 startup samples; exact same B/J/P full16 route counts, zero scalar, zero allocation/deallocation. Separate P delayed packed, R original4x and S slew4x reference single passes, not paired speed evidence.

| Rate | B mean (equal case) | J mean | B misses /40500 | J misses /40500 | B/J full no-MIDI misses | B/J max |
|---|---:|---:|---:|---:|---:|---:|
|48k|1.851681|1.289855|139|62|118/61|5.2126/4.5333|
|96k|3.686653|2.473023|36010|19771|33594/18798|9.5107/6.6947|

48k J cases46/44 zero misses but 51/52 worsened count, 54 14 misses; high-rate 51/52/54/55 still ~4044/4316/4318/4283 misses per 4500. Pooled p99.9 J case54 3.635725 at 48k and 5.340100 at 96k. No stable deadline or headroom, runner variation not scheduler proof.

Source-only 32-frame delay is NOT host compensation. Offline shift J vs B fixed +32 yields whole waveform differences approx -26.86 to -32.12 dB 48k, -27.19 to -35.96 dB 96k; J vs P much smaller (-74 to -101.5 at48k, -89 to -118 at96k). First 0–2ms J vs B even after shift: 48k +0.237 to +4.150 relative error, median +3.959; 96k -7.612 to -3.251 median -3.330. Actual onset RMS 56 -38.950 vs -34.108 dBFS, 57 -40.547 vs -33.292 (J vs B +4.84/+7.25); 96k +2.126/+3.799. 2–20ms errors -32.21 to -26.91 and -38.55 to -32.92. Release3–3.1s new fixtures errors -54.263/-52.873 (48) and -60.127/-58.96 (96); late4–5 and last100ms both digital zero. J vs S reference waveform error -10 to -12.77 at48k and -14.5 to -17.69 at96k, not alias or perception. No sound equivalence. Downstream age mismatch is a concrete onset hypothesis, not proven sole cause. No full ordinary regression/factory/DAW/installer performed. Production remains 4x; no release.
