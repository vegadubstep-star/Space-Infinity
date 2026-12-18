#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=0.9.27
bundle="native-vst3/build/SpaceInfinity_artefacts/Release/VST3/SPACE INFINITY.vst3"
bank="native-vst3/Presets/Space-Infinity-Factory-Batch.zip"
prefix="SPACE_INFINITY_${version}_macOS_Universal"
mkdir -p release/audit release/macos
test -d "$bundle"
test "$(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$bundle/Contents/Info.plist")" = "$version"
bin=$(/usr/libexec/PlistBuddy -c 'Print CFBundleExecutable' "$bundle/Contents/Info.plist")
archs=$(lipo -archs "$bundle/Contents/MacOS/$bin")
[[ " $archs " == *" arm64 "* && " $archs " == *" x86_64 "* ]]
cmp "$bank" "$bundle/Contents/Resources/Space-Infinity-Factory-Batch.zip"
mkdir -p "$bundle/Contents/Resources/Licenses"
for notice in ATTRIBUTION.md SALAMANDER-CC-BY-3.0.txt VSCO-CC0-1.0.txt DIGITAL_PIANO_PROVENANCE.json FLUTE_PROVENANCE.json; do
  cp "docs/factory60/$notice" "$bundle/Contents/Resources/Licenses/"
done
codesign --force --deep --sign - "$bundle"
codesign --verify --deep --strict --verbose=2 "$bundle"
ditto -c -k --sequesterRsrc --keepParent "$bundle" "release/macos/${prefix}_VST3.zip"
unzip -t "release/macos/${prefix}_VST3.zip"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
root="$tmp/root"
mkdir -p "$root/Library/Audio/Plug-Ins/VST3" "$tmp/scripts"
ditto "$bundle" "$root/Library/Audio/Plug-Ins/VST3/SPACE INFINITY.vst3"
cat > "$tmp/scripts/preinstall" <<'PRE'
#!/bin/bash
set -e
# Only the managed VST3 bundle, never user presets or project files.
target="${3%/}/Library/Audio/Plug-Ins/VST3/SPACE INFINITY.vst3"
if [ -e "$target" ]; then /bin/rm -rf -- "$target"; fi
PRE
chmod +x "$tmp/scripts/preinstall"
pkg="$PWD/release/macos/${prefix}_Setup.pkg"
pkgbuild --root "$root" --identifier com.orbitalaudio.spaceinfinity --version "$version" --install-location / --scripts "$tmp/scripts" "$pkg"
pkgutil --expand-full "$pkg" "$tmp/expanded"
test -f "$tmp/expanded/PackageInfo"
installed="/Library/Audio/Plug-Ins/VST3/SPACE INFINITY.vst3"
# Hosted runner only. Require successful clean installation and replacement.
test -n "${GITHUB_ACTIONS:-}"
test ! -e "$installed"
sudo installer -pkg "$pkg" -target /
cmp "$bank" "$installed/Contents/Resources/Space-Infinity-Factory-Batch.zip"
codesign --verify --deep --strict "$installed"
sudo touch "$installed/obsolete-ci-marker"
sudo installer -pkg "$pkg" -target /
test ! -e "$installed/obsolete-ci-marker"
cmp "$bank" "$installed/Contents/Resources/Space-Infinity-Factory-Batch.zip"
codesign --verify --deep --strict "$installed"
sudo rm -rf -- "$installed"
sudo pkgutil --forget com.orbitalaudio.spaceinfinity
test ! -e "$installed"
echo "macOS clean install, replacement and managed-bundle removal: PASS; universal slices: $archs; runner: $(uname -m); ad-hoc signed, not notarized."
