#!/usr/bin/env bash
# Build and run the cache test, then check that each mutant of the cache header fails it.
# Usage: tests/run-host-test.sh <scratch-dir>
set -u
here=$(cd "$(dirname "$0")" && pwd); out=${1:?scratch dir}
mkdir -p "$out/m"; ulimit -c 0
flags="$(pkg-config --cflags --libs icu-uc) -lpthread"
build() { cc -O1 -g -Wall -Wno-deprecated-declarations "$@" $flags; }
cp "$here/../CFStringTokenizerCache.h" "$out/m/orig.h"
runt() { # name header-file extra-cc-flags
  mkdir -p "$out/$1"; cp "$2" "$out/$1/CFStringTokenizerCache.h"; mkdir -p "$out/$1/t"
  cp "$here/CFStringTokenizerCacheTest.c" "$out/$1/t/"
  ( cd "$out/$1/t" && { build ${3:-} -o ../test CFStringTokenizerCacheTest.c >build.log 2>&1 || { echo BUILDFAIL; exit; }; }
    timeout 120 ../test >log 2>&1; rc=$?; tail -2 log; [ $rc = 0 ] && echo OK )
}
rc=0
echo "== real"; r=$(runt real "$here/../CFStringTokenizerCache.h" ""); echo "$r"; [[ $r == *OK* ]] || { echo REAL-FAILED; rc=1; }
echo "== real+tsan"; r=$(runt realtsan "$here/../CFStringTokenizerCache.h" "-fsanitize=thread"); echo "$r"; [[ $r == *OK* ]] || { echo REAL-FAILED; rc=1; }
mut() { # name sed-expr [flags]
  sed "$2" "$here/../CFStringTokenizerCache.h" > "$out/m/$1.h"
  cmp -s "$out/m/$1.h" "$out/m/orig.h" && { echo "mutant $1 did not apply"; rc=1; return; }
  r=$(runt "$1" "$out/m/$1.h" "${3:-}"); if [[ $r == *BUILDFAIL* ]]; then echo "mutant $1 BUILD FAILED"; rc=1; elif [[ $r == *OK* ]]; then echo "mutant $1 SURVIVED"; rc=1; else echo "mutant $1 killed"; fi
}
mut notext 's/ubrk_setText(clone, text, len, &err);/(void)text;(void)len;/'
mut noclone 's/clone = __CFSTSafeClone(__CFSTParagraphProto, NULL, NULL, &err);/clone = __CFSTParagraphProto;/'
mut nocache 's/__CFSTParagraphProto == NULL/1/'
mut nofailcheck 's/U_FAILURE(err) \&\& clone/err != U_ZERO_ERROR \&\& clone/'
mut nolock '/pthread_mutex_\(un\)\?lock/d' "-fsanitize=thread"
exit $rc
