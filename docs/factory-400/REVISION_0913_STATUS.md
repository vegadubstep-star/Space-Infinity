# Infinity 0.9.13 working revision

Not a released or validated installer. The current factory shortlist is not yet the shipped bank.

The visible instrument name and VST3 class display name are now Infinity. The manufacturer code, plug-in code, bundle ID, installer AppId, installed bundle path and saved-preset directory retain their released identities so the rename does not create a second instrument or strand saved work.

Wavetable import resolution is explicitly labelled as an import setting. Imported 1024/2048-point frames are converted off the audio thread to the existing 512-point playback tables; this setting does not multiply real-time voice cost.

The working revision adds original synthesised Click, Wood knock, Hard tap, Stick and Rim attacks, with a separate pitch control. The original noiseType parameter and its three colours are unchanged; new IDs are appended. Retrigger repeats the original attack; Free varies its strike according to the running noise source. Pitch applies to the pitched attacks, not continuous white noise.

New patches use a full-velocity cutoff reference so softer notes close an otherwise open low-pass filter. New analogue macro travel is stronger at intermediate settings and retains zero/maximum boundaries. Saved states without expressionRevision retain the released velocity and analogue response. Factory shortlist preparation migrates the baseline settings and records cutoff range limits.

Detune front-panel travel changes from a power of 2.5 to 1.5, exposing the useful trance-saw range sooner while retaining fine drag precision. Saved parameter values and oscillator tuning equations do not change.

LFO bend drags can now extend beyond the original curvature, using three appended lfoBendRange parameters. Other segments are rescaled when extending the range so their sounding curves remain unchanged. Display, playback, undo and recall use the same effective curve. Released states default to range 1.

Help hints use short musical overviews and one adjustment tip; detailed commands remain in context menus. Final audio, CPU, UI, Windows upgrade and installer checks are still pending.
