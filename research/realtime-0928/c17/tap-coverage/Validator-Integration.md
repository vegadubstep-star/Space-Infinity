# Proposed release preflight supplement (not a native result)

This is a fail-closed CSV validator for the *separate* actual workload census in this folder. It does not replace or loosen the complete uninstrumented preflight in the existing 0.9.28 packaging draft. The actual coverage binary must be built from the exact same final candidate and quality configuration with only the coverage overlay; the overlay is currently pinned to C17 source and must be reviewed/rebased if the release candidate changes.

After the final native coverage job, record exact native platform name, candidate commit, same workflow run, quality settings, purpose `isolated-tap-coverage-no-timing`, SHA256 of the actual census CSV, and SHA256 of the two distinct native binaries. These fields must come from actual workflow output; do not synthesize them from this specification. The uninstrumented binary hash must also be compared against the earlier native ABBA candidate hash. Preserve the overlay implementation hash and compile flags with evidence. The separate coverage CSV is not the timing CSV. Native audio/callback/CTest/119 input evidence still requires the prior independent checks.

Example placement for the final packager (design only):
```text
realtime/tap-coverage/tap-coverage.csv
realtime/tap-coverage/provenance.json
```
Invoke `validate_tap_coverage.py <csv> <provenance> --platform <windows|macos> --commit <actual SHA> --workflow-run <actual run>` on each OS after the existing full timing and quality validation, before packaging. Fail on any missing file, mismatch or nonzero exit. Include raw census and hashes in evidence manifest. Ensure manual and performance report distinguishes nominal slot counts from physical waveform evaluations and notes the coverage-only binary is intentionally excluded from timing. This document makes no claim the draft is wired into the current diagnostic workflow.

Synthetic unit test: 97 constructed validator-only rows accepted; 10 invalid mutations (missing/duplicate rows, quality, waveform configuration, insufficient coincident duration/overlap, missing taps, disabled oscillator, coincident peaks, invalid counts) rejected. This exercises the validator, not DSP. No native evidence exists from the test, no packaging, no release gate passed.
