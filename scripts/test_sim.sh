#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/data/assets/packed" data/screenshots
printf x > "$tmp/data/assets/packed/assets.bin"
export SDL_VIDEODRIVER=dummy
for flag in OFF ON; do
    cmake -S sim -B build/sim -GNinja -DWATCH_CODEX="$flag" "$@"
    cmake --build build/sim -j 6
    exe="$PWD/build/sim/qw_sim"
    status=0
    (cd "$tmp" && "$exe" duo) > "$tmp/output" 2>&1 || status=$?
    test "$status" = 2 && grep -q 'incomplete assets pack' "$tmp/output" || { cat "$tmp/output"; exit 1; }
    "$exe" duo
    mkdir -p "build/screens-$flag"
    cp data/screenshots/{en,zh}_*.png "build/screens-$flag/"
done
