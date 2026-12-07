# SPACE INFINITY 0.9.12

Close FL Studio and other plug-in hosts before installing. Extract the installer
ZIP and run `SPACE_INFINITY_0.9.12_Windows_x64_Setup.exe`. The installer includes
all 400 factory sounds and required sample resources; no bank import is
needed. Rescan SPACE INFINITY in the host if the old plug-in remains cached.

Setup replaces the previous installation under the same application identity
and removes its obsolete plug-in bundle files. It checks for an in-use module
before removing anything; close the host and retry if it is locked. It does not
delete your saved presets, recordings or projects.

Save a copy of important projects before testing an update. Existing user
presets and personalised factory replacements are preserved by the updater.

For the pad CPU comparison, try the same chord passage and host buffer size.
The refreshed factory pads start with x3 off. Existing saved projects retain
their own release and x3 settings, so reload the factory preset to audition its
new defaults.

The new resource-backed bank requires the matching 0.9.12 plug-in. User exports
embed their recordings so that saved projects do not depend on a loose sample
folder. See `UPDATE_0912.md` for the sound and compatibility notes.
