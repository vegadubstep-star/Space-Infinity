# Init-only instrument bank — 6 December 2026

The user requested removal of the existing synth presets before a new song-based bank is authored. The main factory definition list is empty; Init retains its existing settings. The Heritage, Lush Trance and Orbit Voices archives are no longer compiled into the plug-in, installed automatically or listed in the current Windows delivery manifest. Historical source archives remain in the repository as recovery/test fixtures and are not new-install content.

A fresh library contains **Init only**. Existing libraries retire untouched automatically installed sounds by stable key, metadata and known shipped audio-state hashes, including known previous versions. Personal saved presets, metadata edits and changed sound files are retained. Saved replacements of removed main-factory slots are copied into stable personal entries; original replacement files remain intact. The old bank index is backed up before the migration is persisted.

Retirement runs once per metadata revision under an inter-process lock. Repeated startup cannot reinstall the removed banks. Later explicit imports and new personal presets remain usable. Restore Factory restores Init while retaining personal presets. Saved DAW state continues to recall its parameters and embedded samples even when its old factory key is no longer listed.

The 100 editable arp patterns and effect/gate shapes are tool settings, separate from the removed instrument patches. Sampler source assets remain available.

Verification covers Init-only startup, repeat startup, upgrade from all three old extra banks, personal saves and edits, retention of replaced factory files, state recall with a retired key, browser/save/replace/export/ordering and concurrent startup. See native test logs in this folder. Four audition suites specific to the deleted authored bank (35 old bass patches, groove bank, old leads and old Airwave pad) are no longer registered as current-bank tests. Their historical source remains; core DSP/sampler/FX checks and manual archive-import tests stay registered.

No installer, ZIP or release was generated or sent. Windows/FL Studio testing remains pending for this source revision.

Native Linux verification: **8/8 selected suites passed, 39.60 s** (`NATIVE-CHECKS.txt`). Host parameter layout and audio-render source remain unchanged (`CODE-COMPATIBILITY.json`). This is a bank/lifecycle change, not a new sound-quality audit.
