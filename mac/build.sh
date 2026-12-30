#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
root="$PWD"
out="${ORBITPAL_OUT:-$root/build/mac}"
app="$out/OrbitPal.app"
export MACOSX_DEPLOYMENT_TARGET=26.0
mkdir -p "$out"
stage=$(mktemp -d "$out/stage.XXXXXX")
trap 'rm -rf "$stage"' EXIT
base="$stage/OrbitPal.app/Contents"
mkdir -p "$base/MacOS" "$base/Resources"
python -m PyInstaller -y --clean --onedir --name Engine --distpath "$base/Resources" --specpath "$stage" --workpath "$stage/pyi" --exclude-module faster_whisper --exclude-module opencc bridge/talk.py
engine="$base/Resources/Engine"
swiftc -O bridge/VoiceDraft.swift -o "$engine/VoiceDraft"
swiftc -O -parse-as-library bridge/LocalSpeech.swift -o "$engine/LocalSpeech"
"$engine/Engine" --doctor
"$engine/VoiceDraft" --test-selection qoder
"$engine/VoiceDraft" --test-selection codex
cp -R mac/Avatars "$base/Resources/"
cp mac/OrbitPal.swift "$stage/main.swift"
swiftc -O "$stage/main.swift" mac/Preferences.swift mac/Cities.swift mac/Radio.swift -o "$base/MacOS/OrbitPal"
cp mac/Info.plist.in "$base/Info.plist"
plutil -lint "$base/Info.plist"
codesign --force --deep --sign "${ORBITPAL_SIGN_IDENTITY:--}" "$stage/OrbitPal.app"
codesign -v --deep --strict "$stage/OrbitPal.app"
if test -d "$app"; then mv "$app" "$stage/previous.app"; fi
mv "$stage/OrbitPal.app" "$app"
"$app/Contents/MacOS/OrbitPal" --self-test
