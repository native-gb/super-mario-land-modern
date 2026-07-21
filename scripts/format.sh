#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
mapfile -d '' sources < <(
    git -C "$repo_root" ls-files --cached --others --exclude-standard -z -- '*.cpp' '*.hpp'
)
cd "$repo_root"

if [[ "${1:-}" == "--check" ]]; then
    clang-format --dry-run --Werror "${sources[@]}"
    exit
fi

clang-format -i "${sources[@]}"
