#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/native-gb-sml-modern-clean.XXXXXX")"
checkout="$work_root/source"
build="$work_root/build"
trap 'chmod -R u+w "$work_root"; rm -rf -- "$work_root"' EXIT

"$repo_root/scripts/audit-distribution.py"

mkdir -p "$checkout"
git -C "$repo_root" archive HEAD | tar -x -C "$checkout"

if git -C "$repo_root" ls-files | \
        grep -E '\.(gb|gbc|gba|sav|ss[0-9]|png|gif|wav|flac|ogg)$' >/dev/null; then
    echo "Tracked ROM, capture, save-state, or extracted asset found." >&2
    exit 1
fi

cmake -S "$checkout" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DSML_MODERN_STRICT=ON \
    -DSML_MODERN_WARN_AS_ERROR=ON \
    -DSML_MODERN_GUBSY_DIR="$work_root/missing-gubsy" \
    -DSML_MODERN_GB_AUDIO_DIR="$work_root/missing-gb-audio" \
    -DSML_MODERN_TEST_ROM="$work_root/missing-rom.gb" \
    "${@}"
cmake --build "$build" --parallel
ctest --test-dir "$build" --output-on-failure

if strings "$build/native-gb-super-mario-land-modern" | \
        grep -E 'native-gb-super-mario-land-re|GBRE|mGBA|gbre_live' >/dev/null; then
    echo "Private reverse-engineering runtime string found in the executable." >&2
    exit 1
fi

"$checkout/scripts/audit-distribution.py" \
    --artifact "$build/native-gb-super-mario-land-modern"

echo "Clean public no-ROM checkout passed."
