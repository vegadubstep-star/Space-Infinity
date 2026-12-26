# Actual captured note-stage bank differential replay

Actual Windows capture run 51860716759 job160334817439, artifact17878700561 (160304086 bytes, SHA256 407178d8180577fbfe943db5e195dde00efdbfe48283264ae291c98fc162bc4f, all 64 ZIP entries CRC verified; original native exact replay and independent capture verification at issue #1 comment 8078831948). 514536 actual records from 22 case/rate/suite groups. 509128 adjacent captured states continuous, 5408 initial or noncontiguous, 352 downstream owner switches, 9752 early records outside stage bank. 478648 mode0 eight-note onepole AVX2 and 35888 mode4 four-note stereo SVF double precision bank visits, all 514536 exact local scalar/vector stages and all final stage state values; no scalar remainder. Original nonlinear stages unchanged in scalar finish. The compiled GCC scalar replay is not always identical to Windows MSVC native capture: 493487/514536 exact; others differ. The initial attempt to demand native-bit equality failed in negative54 at frame36 slot3 even for the unchanged GCC reference replay. Changed qualification to exact comparison against local scalar on independently initialized actual captured input/state; do not claim cross-compiler bit parity or stateful propagation over differing libm results. Captured continuity itself is separately checked exactly. This is not a callback benchmark or complete native rate/4x equivalence. No new capture job.

Build:
```
g++ -std=c++17 -O3 -mavx2 -ffp-contract=off packet_bank.cpp -o packet_bank
gzip -dc path/to/note-packets-54.bin.gz | ./packet_bank
```
All 22 artifact binary files used, CSV includes exact route multiplicity, local vs native equality, and owner/continuity. Retain this reusable fixture for subsequent bank changes. Major combined source/control/colour/VCA architecture and actual callback gate still needed, not another isolated filter test.
