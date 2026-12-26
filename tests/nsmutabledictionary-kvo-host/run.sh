#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for __NSCFDictionary KVO-bit fast path, aligned-pointer KVO bit,
# setDictionary:self, presized bulk ops, and removeObjectsForKeys:.
# Usage: run.sh [scratch-dir]
# Env: NSDICT_M, CFDICT_C (alternate source paths, e.g. origin/master).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
dict_src=${NSDICT_M:-$here/../../NSDictionary.m}
cfdict_src=${CFDICT_C:-$here/../../CFDictionary.c}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

: > "$out/cfdict-kvo.inc"
: > "$out/dict-helpers.inc"
: > "$out/dict-cat-methods.inc"
: > "$out/cfdict-methods.inc"

awk '
  /^CF_INLINE CFIndex __CFDictionaryGetKVOBit\(/ { fn=1; found++ }
  /^CF_INLINE void __CFDictionarySetKVOBit\(/ { fn=1; found++ }
  /^CF_EXPORT CFIndex _CFDictionaryGetKVOBit\(/ { fn=1; found++ }
  /^CF_EXPORT void _CFDictionarySetKVOBit\(/ { fn=1; found++ }
  fn { print; if (/^}$/) fn=0 }
  END { if (found != 4) exit 1 }
' "$cfdict_src" > "$out/cfdict-kvo.inc"

awk '
  /^static const NSUInteger kDictPresizeMax/ { print; next }
  /^static void cfdict_set_entry\(/ { helper=1 }
  helper { print; if (/^}$/) helper=0; next }
  /^@implementation NSMutableDictionary \(NSExtendedMutableDictionary\)/ { sec="cat"; next }
  /^@implementation __NSCFDictionary$/ { sec="cf"; next }
  /^@end$/ { sec=""; method=0; next }
  sec == "cat" && /^- \(void\)(addEntriesFromDictionary|setDictionary):/ { method=1; cat_count++ }
  sec == "cf" && /^- \(void\)(setObservationInfo|setObject|addEntriesFromDictionary|setDictionary|removeObjectsForKeys):/ { method=1; cf_count++ }
  sec == "cat" && method { print > cat_out }
  sec == "cf" && method { print > cf_out }
  method && /^}$/ { method=0 }
  END {
    if (cat_count != 2) exit 1
    if (cf_count < 2) exit 1
  }
' cat_out="$out/dict-cat-methods.inc" cf_out="$out/cfdict-methods.inc" "$dict_src" > "$out/dict-helpers.inc"

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wno-unused-function -Wno-objc-root-class \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions \
  -I"$out" -o "$out/nsmutabledictionary-kvo-host" "$here/harness.m" ${OBJC_LIBS:--lobjc}
"$out/nsmutabledictionary-kvo-host"
