#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSNumber.m (__NSCFNumber & __NSCFBoolean) bugs and caching.
# Usage: run.sh [scratch-dir]
# Env: NSNUMBER_M (alternate NSNumber.m path).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSNUMBER_M:-$here/../../NSNumber.m}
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
' "$src" > "$out/nsnumber_body.inc"

echo "=== standard (-O2 -Wall -Wextra) ==="
# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -fconstant-string-class=MockConstString \
  -I"$out" -I"$here" -o "$out/nsnumber-bool-host" "$here/harness.m" \
  ${OBJC_LIBS:--lobjc -lm -lpthread}
"$out/nsnumber-bool-host"

echo "=== ubsan (-O1 -g -fsanitize=undefined -fno-sanitize-recover=all) ==="
# shellcheck disable=SC2086
${CC:-clang} -O1 -g -fsanitize=undefined -fno-sanitize-recover=all \
  -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -fconstant-string-class=MockConstString \
  -I"$out" -I"$here" -o "$out/nsnumber-bool-host-ubsan" "$here/harness.m" \
  ${OBJC_LIBS:--lobjc -lm -lpthread}
"$out/nsnumber-bool-host-ubsan"
