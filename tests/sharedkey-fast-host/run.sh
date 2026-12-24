#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSSharedKeySet and NSSharedKeyDictionary.
# Usage: run.sh [scratch-dir]
# Env: SHAREDKEY_DIR (alternate directory containing NSSharedKeySet.m and NSSharedKeyDictionary.m).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
dir=${SHAREDKEY_DIR:-$here/../..}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '/^[[:space:]]*#(import|include|warning) / { next } { print }' "$dir/NSSharedKeySet.m" > "$out/sks_body.inc"
awk '/^[[:space:]]*#(import|include|warning) / { next } { print }' "$dir/NSSharedKeyDictionary.m" > "$out/skd_body.inc"

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -fconstant-string-class=MockConstString \
  -I"$out" -I"$here" -o "$out/sharedkey-fast-host" "$here/harness.m" ${OBJC_LIBS:--lobjc}
"$out/sharedkey-fast-host"
