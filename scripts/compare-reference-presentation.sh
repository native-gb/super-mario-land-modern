#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
reference_root="${SML_REFERENCE_ROOT:-$repo_root/../native-gb-super-mario-land}"
modern_build="${SML_MODERN_BUILD_DIR:-$repo_root/build-debug}"
reference_build="${SML_REFERENCE_BUILD_DIR:-$reference_root/build-debug}"
rom="${1:-$repo_root/roms/Super Mario Land (World) (Rev A).gb}"

cmake --build "$modern_build" --target sml-modern-presentation-capture --parallel
cmake --build "$reference_build" --target native-gb-sml-presentation-capture --parallel

work_root="$(mktemp -d "${TMPDIR:-/tmp}/sml-presentation-compare.XXXXXX")"
trap 'chmod -R u+w "$work_root"; rm -rf -- "$work_root"' EXIT
modern="$work_root/modern"
reference="$work_root/reference"

"$modern_build/sml-modern-presentation-capture" "$rom" "$modern" >/dev/null
"$reference_build/native-gb-sml-presentation-capture" "$rom" "$reference" >/dev/null

count=0
for capture in "$modern"/*.ppm; do
    name="${capture##*/}"
    if ! cmp -s "$capture" "$reference/$name"; then
        echo "Presentation mismatch: $name" >&2
        exit 1
    fi
    count=$((count + 1))
done

if [[ "$count" -eq 0 ]]; then
    echo "No modern presentation captures were produced." >&2
    exit 1
fi
echo "$count modern presentation captures match the native reference exactly."
