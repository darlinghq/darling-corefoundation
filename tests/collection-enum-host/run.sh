#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for fast NSSet/NSDictionary/__NSCFDictionary enumeration and allKeys/allValues.
# Usage: run.sh [scratch-dir]
# Env: NSDICT_M, NSSET_M (alternate source paths, e.g. origin/master).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
dict_src=${NSDICT_M:-$here/../../NSDictionary.m}
set_src=${NSSET_M:-$here/../../NSSet.m}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

: > "$out/dict-consts.inc"
: > "$out/dict-base-methods.inc"
: > "$out/dict-methods.inc"
: > "$out/cfdict-methods.inc"
: > "$out/set-methods.inc"

awk '
  /^static const NSUInteger kDictStackObjectsSize/ { print; next }
  /^static id \*grow_dict_buf\(/ { helper=1 }
  /^static NSArray \*copy_cfdict_elements\(/ { helper=1 }
  helper { print; if (/^}$/) helper=0; next }
  /^@implementation NSDictionary$/ { sec="base"; next }
  /^@implementation NSDictionary \(NSExtendedDictionary\)/ { sec="ext"; next }
  /^@implementation __NSCFDictionary$/ { sec="cf"; next }
  /^@end$/ { sec=""; method=0; next }
  sec == "base" && /^- \(NSUInteger\)countByEnumeratingWithState:/ { method=1; base_count++ }
  sec != "" && sec != "base" && /^- \((NSArray \*\)(allKeys|allValues)$|void\)enumerateKeysAndObjectsWithOptions:)/ {
    method=1
    if (sec == "ext") ext_count++
    if (sec == "cf") cf_count++
  }
  sec == "base" && method { print > base_out }
  sec == "ext" && method { print > ext_out }
  sec == "cf" && method { print > cf_out }
  method && /^}$/ { method=0 }
  END {
    if (base_count != 1) exit 1
    if (ext_count != 3) exit 1
    if (cf_count != 3 && cf_count != 0) exit 1
  }
' base_out="$out/dict-base-methods.inc" ext_out="$out/dict-methods.inc" cf_out="$out/cfdict-methods.inc" "$dict_src" > "$out/dict-consts.inc"

awk '
  /^- \(void\)enumerateObjectsWithOptions:\(NSEnumerationOptions\)opts usingBlock:/ { method=1; found=1 }
  method { print }
  method && /^}$/ { method=0 }
  END { exit !found }
' "$set_src" > "$out/set-methods.inc"

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wno-unused-function -Wno-objc-root-class \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fblocks \
  -I"$out" -o "$out/collection-enum-host" "$here/harness.m" ${OBJC_LIBS:--lobjc}
"$out/collection-enum-host"
