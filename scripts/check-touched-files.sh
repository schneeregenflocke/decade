#!/usr/bin/env bash
# Runs clang-tidy or clangd over the files a commit touches.
# Usage: check-touched-files.sh clang-tidy|clangd <file>...
set -euo pipefail

tool=$1
shift

if [[ ! -f build/compile_commands.json ]]; then
  echo "build/compile_commands.json is missing: configure build/ first (operations.md)" >&2
  exit 1
fi

RunClangTidy() {
  # build/ may hold GCC, whose options clang does not know.
  clang-tidy --quiet -p build --warnings-as-errors='*' \
    --removed-arg=-mno-direct-extern-access \
    --extra-arg=-Wno-unknown-warning-option \
    --extra-arg=-Wno-c23-extensions "$1"
}

RunClangd() {
  clangd --check="$1" --check-locations=false
}

CheckFile() {
  local output
  if ! output=$("$1" "$2" 2>&1); then
    printf '%s:\n%s\n' "$2" "$(grep -vE '^[IV]\[' <<<"$output")"
    return 1
  fi
}
export -f RunClangTidy RunClangd CheckFile

# clang-tidy reads a header through the unit of the same name.
UnitsOf() {
  local file unit
  for file in "$@"; do
    unit=${file%.*}.cpp
    if [[ -f $unit ]]; then echo "$unit"; fi
  done | sort -u
}

jobs=$((($(nproc) + 1) / 2))
case $tool in
  clang-tidy) UnitsOf "$@" | xargs -r -P "$jobs" -I{} bash -c 'CheckFile RunClangTidy "$1"' _ {} ;;
  clangd) printf '%s\n' "$@" | xargs -r -P "$jobs" -I{} bash -c 'CheckFile RunClangd "$1"' _ {} ;;
  *)
    echo "unknown tool: $tool" >&2
    exit 2
    ;;
esac
