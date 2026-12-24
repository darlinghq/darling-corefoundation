#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSArray stack buffers, O(N) removals, bug fixes, and __NSCFArray bulk ops.
# Usage: run.sh [scratch-dir]
# Env: NSARRAY_M (alternate NSArray.m path, e.g. /tmp/claude/NSArray.orig.m).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSARRAY_M:-$here/../../NSArray.m}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '
  /^#define STACK_BUFFER_SIZE/ { print; next }
  /^static inline id \*_acquireArrayBuf\(/ { fn=1 }
  /^static id \*_growArrayBuf\(/ { fn=1 }
  fn { print; if (/^}$/) fn=0; next }
  /^@implementation NSMutableArray$/ { sec="mut"; next }
  /^@implementation NSMutableArray \(NSExtendedMutableArray\)$/ { sec="mutcat"; next }
  /^@implementation NSArray \(NSExtendedArray\)$/ { sec="ext"; next }
  /^@implementation NSArray \(NSArrayCreation\)$/ { sec="create"; next }
  /^@implementation __NSCFArray$/ { sec="cf"; next }
  /^@implementation / { sec=""; method=0; next }
  /^@end$/ { sec=""; method=0; next }
  sec == "mut" && /^- \(void\)setArray:/ { method=1; outf=mut_out }
  sec == "mutcat" && /^- \(void\)(removeObject|removeObjectsInArray|sortRange|addObjectsFromArray):/ { method=1; outf=mutcat_out }
  sec == "mutcat" && /^- \(void\)removeObjectIdenticalTo:/ { method=1; outf=mutcat_out }
  sec == "ext" && /^- \(NSArray \*\)(arrayByAddingObject|arrayByAddingObjectsFromArray|subarrayWithRange|objectsAtIndexes):/ { method=1; outf=ext_out }
  sec == "ext" && /^- \(void\)makeObjectsPerformSelector:.*withObject:/ { method=1; outf=ext_out }
  sec == "ext" && /^- \(void\)enumerateObjectsWithOptions:/ { method=1; outf=ext_out }
  sec == "ext" && /^- \(NSUInteger\)indexOfObjectWithOptions:/ { method=1; outf=ext_out }
  sec == "ext" && /^- \(NSIndexSet \*\)indexesOfObjectsWithOptions:/ { method=1; outf=ext_out }
  sec == "create" && /^[+-] \(instancetype\)(arrayWithObjects|arrayWithArray|initWithArray):/ { method=1; outf=create_out }
  sec == "create" && /^- \(instancetype\)initWithObjects:\(id\)firstObj/ { method=1; outf=create_out }
  sec == "create" && /^- \(instancetype\)initWithArray:\(NSArray \*\)other range:/ { method=1; outf=create_out }
  sec == "cf" && /^- \(void\)(replaceObjectsInRange|addObjectsFromArray|setArray):/ { method=1; outf=cf_out }
  method {
    if ($0 ~ /^#if __BLOCKS__/ || $0 ~ /^#endif/) next
    print > outf
    if (/^}$/) method=0
  }
' mut_out="$out/mut.inc" mutcat_out="$out/mutcat.inc" ext_out="$out/ext.inc" create_out="$out/create.inc" cf_out="$out/cf.inc" "$src" > "$out/helpers.inc"

for f in helpers.inc mut.inc mutcat.inc ext.inc create.inc cf.inc; do
    touch "$out/$f"
done

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wno-unused-function -Wno-objc-root-class \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions -fblocks \
  -fconstant-string-class=MockConstString \
  -I"$out" -o "$out/nsarray-bulk-ops-host" "$here/harness.m" ${OBJC_LIBS:--lobjc}
"$out/nsarray-bulk-ops-host"
