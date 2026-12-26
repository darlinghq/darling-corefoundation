#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSOrderedSet hashing, stack buffers, bulk ops, and bug fixes.
# Usage: run.sh [scratch-dir]
# Env: NSORDEREDSET_M (alternate NSOrderedSet.m path, e.g. /tmp/claude/NSOrderedSet.orig.m).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSORDEREDSET_M:-$here/../../NSOrderedSet.m}
hash_hdr=$here/../../NSBasicHash.h
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '
  /^#define NUM_BUCKET_SIZES/ { print; next }
  /^static const NSUInteger __NSBasicHashIPrimes/ { p=1 }
  /^static const NSUInteger __NSBasicHashCapacities/ { p=1 }
  /^static inline NSUInteger __NSBasicHashGetSizeIdx/ { p=1 }
  /^static inline void \*NSBasicHashAllocate/ { p=1 }
  /^static inline void NSBasicHashDeallocate/ { p=1 }
  p { print; if (/^};?$/ || /^}$/) p=0 }
' "$hash_hdr" > "$out/hash_tables.inc"

awk '
  /^#define STACK_BUFFER_SIZE/ { print; next }
  /^static inline id \*_acquireOrderedSetBuf\(/ { fn=1 }
  /^static inline NSUInteger \*_acquireIdxBuf\(/ { fn=1 }
  /^static inline BOOL _rangeExceeds\(/ { fn=1 }
  fn { print; if (/^}$/) fn=0; next }
  /^@implementation __NSPlaceholderOrderedSet$/ { sec="ph"; next }
  /^@implementation __NSOrderedSetI$/ { sec="imm"; next }
  /^@implementation __NSOrderedSetM$/ { sec="mut"; next }
  /^@implementation __NSOrderedSetReverseEnumerator$/ { sec="rev"; next }
  /^@implementation NSOrderedSet$/ { sec="base"; next }
  /^@implementation NSMutableOrderedSet$/ { sec="mbase"; next }
  /^@implementation / { sec=""; method=0; next }
  /^@end$/ { sec=""; method=0; next }
  sec == "ph" && /^SINGLETON_RR\(\)/ { print > ph_out; next }
  sec == "ph" && /^[+-] \(id\)(immutablePlaceholder|mutablePlaceholder|initWithObjects:)/ { method=1; outf=ph_out }
  sec == "imm" && /^[+-] \(id\)(__new:|allocWithZone:|copyWithZone:|objectAtIndex:)/ { method=1; outf=imm_out }
  sec == "imm" && /^- \((void\)(dealloc|getObjects:)|NSUInteger\)(count|indexOfObject:|countByEnumeratingWithState:))/ { method=1; outf=imm_out }
  sec == "mut" && /^static / { fn_mut=1; outf=mut_out }
  fn_mut { print > outf; if (/^};?$/) fn_mut=0; next }
  sec == "mut" && /^[+-] \(id\)(__new:|allocWithZone:|objectAtIndex:)/ { method=1; outf=mut_out }
  sec == "mut" && /^- \(BOOL\)containsObject:/ { method=1; outf=mut_out }
  sec == "mut" && /^- \(NSUInteger\)(count|indexOfObject:|countByEnumeratingWithState:)/ { method=1; outf=mut_out }
  sec == "mut" && /^- \(void\)(dealloc|insertObject:|removeObjectAtIndex:|removeObjectsInRange:|removeAllObjects|replaceObjectAtIndex:|getObjects:|_mutate)/ { method=1; outf=mut_out }
  sec == "rev" && /^- \((id\)(initWithObject:|nextObject)|void\)dealloc)/ { method=1; outf=rev_out }
  sec == "base" && /^[+-] \(id\)(orderedSetWithObjects:\(id\)|initWithObjects:\(id\)|initWithOrderedSet:\(NSOrderedSet \*\)orderedSet range:\(NSRange\)range copyItems:|initWithArray:\(NSArray \*\)array range:\(NSRange\)range copyItems:|initWithSet:\(NSSet \*\)set copyItems:)/ { method=1; outf=base_out }
  sec == "base" && /^- \(NSArray \*\)(allObjects|objectsAtIndexes:|sortedArrayFromRange:)/ { method=1; outf=base_out }
  sec == "base" && /^- \(NSUInteger\)(indexOfObject:\(id\)object inRange:|indexOfObjectWithOptions:)/ { method=1; outf=base_out }
  sec == "base" && /^- \(NSIndexSet \*\)indexesOfObjectsWithOptions:/ { method=1; outf=base_out }
  sec == "base" && /^- \(BOOL\)(isEqualToOrderedSet:|intersectsOrderedSet:|intersectsSet:|isSubsetOfOrderedSet:|isSubsetOfSet:)/ { method=1; outf=base_out }
  sec == "base" && /^- \(void\)enumerateObjectsWithOptions:/ { method=1; outf=base_out }
  sec == "mbase" && /^- \(void\)(moveObjectsAtIndexes:|setObject:\(id\)object atIndex:|setOrderedSet:|removeObjectsInRange:|removeObjectsInArray:\(NSArray \*\)array range:|removeObjectsInOrderedSet:\(NSOrderedSet \*\)orderedSet|intersectOrderedSet:|intersectSet:|sortRange:|rollObjectsInRange:|replaceObjectsInRange:|replaceObjectsAtIndexes:|insertObjects:\(NSArray \*\)array atIndexes:|insertObjectsFrom)/ { method=1; outf=mbase_out }
  method {
    print > outf
    if (/^}$/) method=0
  }
' ph_out="$out/ph.inc" imm_out="$out/imm.inc" mut_out="$out/mut.inc" rev_out="$out/rev.inc" base_out="$out/base.inc" mbase_out="$out/mbase.inc" "$src" > "$out/helpers.inc"

for f in helpers.inc ph.inc imm.inc mut.inc rev.inc base.inc mbase.inc; do
    touch "$out/$f"
done

# shellcheck disable=SC2086
${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter -Wno-format-security \
  -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions -fblocks \
  -fconstant-string-class=MockConstString \
  -I"$out" -o "$out/nsorderedset-ops-host" "$here/harness.m" ${OBJC_LIBS:--lobjc}
"$out/nsorderedset-ops-host"
