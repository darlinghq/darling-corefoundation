#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test for NSCharacterSet.m in standard, UBSan, and non-blocks modes,
# plus optional/required baseline failure check against a6ab1e4.
# Usage: run.sh [scratch-dir]
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${NSCHARACTERSET_M:-$here/../../NSCharacterSet.m}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '/^[[:space:]]*#(import|include|warning) / { next } { print }' "$src" > "$out/nscharacterset_body.inc"

common_flags=(-Wall -Wextra -Werror -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter -Wno-deprecated-objc-isa-usage -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions -fconstant-string-class=MockConstString -I"$out" -I"$here")
libs=${OBJC_LIBS:--lobjc -lm}

echo "=== standard (-O2 -Wall -Wextra -Werror -fblocks) ==="
# shellcheck disable=SC2086
${CC:-clang} -O2 -fblocks "${common_flags[@]}" -o "$out/nscharacterset-host" "$here/harness.m" $libs
"$out/nscharacterset-host"

echo "=== ubsan (-O1 -g -fsanitize=undefined -fno-sanitize-recover=all -fblocks) ==="
# shellcheck disable=SC2086
${CC:-clang} -O1 -g -fsanitize=undefined -fno-sanitize-recover=all -fblocks "${common_flags[@]}" -o "$out/nscharacterset-host-ubsan" "$here/harness.m" $libs
"$out/nscharacterset-host-ubsan"

echo "=== no-blocks (-O2 -Wall -Wextra -Werror -fno-blocks -DDARLING_NO_LIBDISPATCH=1) ==="
# shellcheck disable=SC2086
${CC:-clang} -O2 -fno-blocks -DDARLING_NO_LIBDISPATCH=1 "${common_flags[@]}" -o "$out/nscharacterset-host-noblocks" "$here/harness.m" $libs
"$out/nscharacterset-host-noblocks"

if [ "${CHECK_BASELINE:-auto}" != "0" ] && [ -z "${NSCHARACTERSET_M:-}" ]; then
    echo "=== baseline check (a6ab1e4, aborts on first nil guard) ==="
    if git -C "$here/../.." show a6ab1e4:NSCharacterSet.m > "$out/baseline.m" 2>/dev/null; then
        mkdir -p "$out/baseline"
        awk '/^[[:space:]]*#(import|include|warning) / { next } { print }' "$out/baseline.m" > "$out/baseline/nscharacterset_body.inc"
        base_flags=(-Wall -Wextra -Werror -Wno-unused-function -Wno-objc-root-class -Wno-unused-parameter -Wno-deprecated-objc-isa-usage -fobjc-runtime="${OBJC_RUNTIME:-gcc}" -fno-objc-arc -fobjc-exceptions -fexceptions -fconstant-string-class=MockConstString -I"$out/baseline" -I"$here")
        # shellcheck disable=SC2086
        ${CC:-clang} -O2 -fblocks "${base_flags[@]}" -o "$out/nscharacterset-baseline" "$here/harness.m" $libs
        set +e
        "$out/nscharacterset-baseline"
        brc=$?
        set -e
        echo "baseline rc=$brc"
        if [ "$brc" -eq 0 ] || [ "$brc" -eq 126 ] || [ "$brc" -eq 127 ]; then
            echo "ERROR: baseline did not fail as expected (rc=$brc)"
            exit 1
        fi
    elif [ "${CHECK_BASELINE:-auto}" = "1" ]; then
        echo "ERROR: baseline git show unavailable (set CHECK_BASELINE=0 to skip)"
        exit 1
    else
        echo "skipping baseline check (git history unavailable; set CHECK_BASELINE=1 to require)"
    fi
fi
