#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")"/.. && pwd)"
cd "$repo_root"

# A structural pass can delete tracked translation units before the replacement
# files are committed. Feed clang-format only paths that still exist.
sources=()
while IFS= read -r -d '' source; do
    if [[ -f "$source" ]]; then
        sources+=("$source")
    fi
done < <(git ls-files --cached --others --exclude-standard -z -- '*.cpp' '*.hpp')

if [[ "${1:-}" == "--check" ]]; then
    clang-format --dry-run --Werror "${sources[@]}"
    exit
fi

clang-format -i "${sources[@]}"
