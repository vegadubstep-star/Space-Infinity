#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
pkg="$root/SPACE_INFINITY_0.9.28_macOS_Universal_Setup.pkg"
bank="$root/Space-Infinity-Factory-Batch.zip"
manifest="$root/Payload-SHA256.txt"
bundle="/Library/Audio/Plug-Ins/VST3/SPACE INFINITY.vst3"
parent="$(dirname "$bundle")"
scratch=$(mktemp -d)
stage="$parent/.Space-Infinity-stage-$$"
backup="$parent/.Space-Infinity-backup-$$"
activated=0
cleanup() {
  local rc=$?
  if [[ $activated == 1 && $rc != 0 && -d "$backup" ]]; then
    sudo /bin/rm -rf -- "$bundle"
    sudo /bin/mv "$backup" "$bundle"
  fi
  if [[ -e "$stage" ]]; then sudo /bin/rm -rf -- "$stage"; fi
  /bin/rm -rf -- "$scratch"
  if [[ $rc != 0 ]]; then
    printf '\nInstallation did not complete. Do not open your host until the error has been resolved.\n' >&2
  fi
  return "$rc"
}
trap cleanup EXIT
hash() { /usr/bin/shasum -a 256 "$1" | /usr/bin/awk '{print $1}'; }
expected() {
  local result
  result=$(/usr/bin/awk -v k="$1" '$1==k {print $2}' "$manifest")
  [[ "$result" =~ ^[0-9a-f]{64}$ ]] || return 1
  printf '%s' "$result"
}
verify() { [[ -f "$1" && "$(hash "$1")" == "$(expected "$2")" ]]; }
verify "$pkg" setup_sha256
verify "$bank" bank_sha256
if [[ ${1:-} != --ci ]]; then
  echo 'Close FL Studio, Logic, Ableton and other audio hosts before continuing.'
  read -r -p 'Press Return to install Space Infinity, or Ctrl+C to cancel: '
fi
sudo -v
sudo /usr/sbin/installer -pkg "$pkg" -target /
bin=$(/usr/libexec/PlistBuddy -c 'Print CFBundleExecutable' "$bundle/Contents/Info.plist")
[[ -n "$bin" && "$bin" != */* ]]
verify "$bundle/Contents/MacOS/$bin" vst3_sha256
verify "$bundle/Contents/Resources/Space-Infinity-Factory-Batch.zip" generic_bank_sha256
# Stage the exact final collection in a copy of the verified installed bundle.
# Resource replacement changes the signature seal; sign and validate the copy.
localbundle="$scratch/SPACE INFINITY.vst3"
/usr/bin/ditto "$bundle" "$localbundle"
/bin/cp "$bank" "$localbundle/Contents/Resources/Space-Infinity-Factory-Batch.zip"
verify "$localbundle/Contents/Resources/Space-Infinity-Factory-Batch.zip" bank_sha256
/usr/bin/codesign --force --deep --sign - "$localbundle"
/usr/bin/codesign --verify --deep --strict "$localbundle"
# Copy to the destination filesystem before replacing the managed bundle.
[[ ! -e "$stage" && ! -e "$backup" ]]
sudo /usr/bin/ditto "$localbundle" "$stage"
sudo /usr/sbin/chown -R root:wheel "$stage"
verify "$stage/Contents/Resources/Space-Infinity-Factory-Batch.zip" bank_sha256
/usr/bin/codesign --verify --deep --strict "$stage"
sudo /bin/mv "$bundle" "$backup"
activated=1
sudo /bin/mv "$stage" "$bundle"
verify "$bundle/Contents/Resources/Space-Infinity-Factory-Batch.zip" bank_sha256
/usr/bin/codesign --verify --deep --strict "$bundle"
sudo /bin/rm -rf -- "$backup"
activated=0
echo 'Space Infinity installed. Open your host and rescan VST3 instruments if required.'
echo 'Keep your saved projects and personal presets.'
