#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSMutableSet / __NSCFSet set operations extracted from NSSet.m.
# Usage: run.sh [scratch-dir]
# Env: NSSET_M (alternate NSSet.m path, e.g. origin/master, to verify the test fails before the fix).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=${NSSET_M:-$here/../../NSSet.m}
out=${1:-$(mktemp -d)}
mkdir -p "$out"

: > "$out/cat-methods.inc"
: > "$out/cf-methods.inc"

awk '
  /^static const NSUInteger kRemoveAllObjectsStackSize/ { print; next }
  /^static const NSUInteger kSetStackObjectsSize/ { print; next }
  /^static const NSUInteger kSetPresizeMax/ { print; next }
  /^static id \*grow_object_buf\(/ { helper=1 }
  helper { print; if (/^}$/) helper=0; next }
  /^@implementation NSMutableSet \(NSExtendedMutableSet\)/ { sec="cat"; next }
  /^@implementation __NSCFSet/ { sec="cf"; next }
  /^@end$/ { sec=""; method=0; next }
  sec != "" && /^- \(void\)(minusSet|intersectSet|unionSet|setSet):/ {
    method=1
    if (sec == "cat") cat_count++
    if (sec == "cf") cf_count++
  }
  sec == "cat" && method { print > cat_out }
  sec == "cf" && method { print > cf_out }
  method && /^}$/ { method=0 }
  END {
    if (cat_count != 4) exit 1
    if (cf_count != 4 && cf_count != 0) exit 1
  }
' cat_out="$out/cat-methods.inc" cf_out="$out/cf-methods.inc" "$src" > "$out/consts.inc"

clang -O2 -Wall -Wno-unused-function -Wno-objc-root-class -fobjc-runtime=gcc -fobjc-exceptions \
  -I"$out" -o "$out/nsmutableset-set-ops-host" "$here/harness.m" -lobjc
"$out/nsmutableset-set-ops-host"
