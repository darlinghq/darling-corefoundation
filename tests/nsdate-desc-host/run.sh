#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSDate description caching, hash UB/precision, and isEqualToDate:nil.
# Usage: run.sh [scratch-dir]
# Env: NSDATE_M (alternate NSDate.m path).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSDATE_M:-$here/../../NSDate.m}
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
' "$src" > "$out/nsdate_body.inc"

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -fconstant-string-class=MockConstString \
  -I"$out" -I"$here" -o "$out/nsdate-desc-host" "$here/harness.m" ${OBJC_LIBS:--lobjc -lm}
"$out/nsdate-desc-host"
