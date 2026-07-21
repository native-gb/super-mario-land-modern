#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
evidence_root="${SML_EVIDENCE_ROOT:-$repo_root/../native-gb-super-mario-land-re}"
modern_build="${SML_MODERN_BUILD_DIR:-$repo_root/build-debug}"
rom="${1:-$repo_root/roms/Super Mario Land (World) (Rev A).gb}"

cmake --build "$modern_build" --target sml-modern-scenario-trace --parallel
python3 "$evidence_root/scripts/compare-sml-scenarios.py" \
    --rom "$rom" \
    --native "$modern_build/sml-modern-scenario-trace"
