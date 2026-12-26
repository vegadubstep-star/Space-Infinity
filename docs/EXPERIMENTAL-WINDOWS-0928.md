# Experimental Windows FL Studio test — not a CPU-qualified beta

Daniel expressly approved a separately labelled experimental Windows ZIP with known CPU limitations after installer and rollback safety verification on 26 December. This **does not** relax the final release or pad-focused CPU-qualified beta gates.

Use the known exact serial full-4x mode 7 (guarded table/LOD/dependency and frame bank), independently verified on Windows in 51882072439. No later owned-note workers, pinned media changes, approximate interpolation, lower oversample path, or tap/FX cut. Disable existing adaptive pressure release budget for this test. Default flags tested without toggling in the timed mode-7 arm; counted arm explicitly activates counters. Numeric 0.9.28 version, same VST3 plugin identity, original 0.9.27 119-state bank.

Only ship if actual fresh/in-use/upgrade/remove tests, native full tests, 119-state factory audit, same-input exact PCM/float quick scope and actual independently hosted 0.9.27 -> experimental -> 0.9.27 state/installer checks pass. CPU deadline misses explicitly allowed for this experimental artifact only, reported per real pad. Include old proven installer for rollback and original manual. No actual FL Studio project/UI playback or complete tail/audio subjective guarantee; user must test copies of projects. No final or Mac release claim.

Previous 3/7 exact scope 51882072439: all 5762 callbacks with full 24 notes and 16 releases missed deadlines; 4x mode7 full mean ms 6.952/7.554/17.154/16.024/16.933/8.760, deadlines 2.902/2.667/2.667/5.333/5.805/1.333. The new runner's actual results must be used in the ZIP, not these old numbers. 
