#!/bin/sh
# Host test of -[NSCalendar components:fromDate:toDate:options:] with NSCalendarUnitNanosecond.
# The method and its helpers are cut from NSCalendar.m at build time; NSDate, NSDateComponents and
# the CF difference function (ICU ucal_getFieldDifference) are models. It is not a Darling test.
# Usage: run.sh [scratch-dir]   (needs clang, libobjc and ICU)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$(mktemp -d)}
mkdir -p "$out"
awk '/^#define MAX_COMPS/ { on = 1 }
     /^- \(NSDate \*\)dateByAddingComponents:/ { if (on) done = 1; on = 0 }
     on
     END { exit !done }' "$here/../../NSCalendar.m" > "$out/calendar-cut.inc"
clang -O2 -Wall -Wno-unused-function -fobjc-runtime=gcc -I"$out" -o "$out/calendar-nanosecond" \
    "$here/harness.m" -lobjc -licui18n -licuuc -lm
"$out/calendar-nanosecond"
