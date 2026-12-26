#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSCache O(1) LRU eviction, single-lock paths, and bug fixes.
# Usage: run.sh [scratch-dir]
# Env: NSCACHE_M (alternate NSCache.m path).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSCACHE_M:-$here/../../NSCache.m}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '
  /^[[:space:]]*#(import|include|warning) / { next }
  { print }
' "$src" > "$out/nscache_body.inc"

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -fconstant-string-class=MockConstString \
  -I"$out" -I"$here" -o "$out/nscache-lru-host" "$here/harness.m" ${OBJC_LIBS:--lobjc -lpthread}
"$out/nscache-lru-host"
