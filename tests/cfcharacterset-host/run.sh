#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host unit test cutting annex helpers, __CFCharacterSetEqual fast-path cases,
# and CFCharacterSetCreateWithBitmapRepresentation/CreateInvertedSet/CreateMutable
# straight from CFCharacterSet.c.
# Usage: run.sh [scratch-dir]
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
src=${CFCHARACTERSET_C:-$here/../../CFCharacterSet.c}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

extract() {
    local cfile=$1 dir=$2
    mkdir -p "$dir"
    awk '/^#define __CFCSetAnnexBitmapSetPlane/ { on=1 }
         /^CF_INLINE uint8_t __CFCSetGetHeaderValue/ { if (on) done=1; on=0 }
         on
         END { exit !done }' "$cfile" > "$dir/annex_helpers.inc"
    awk '/^CF_INLINE uint8_t __CFCSetGetHeaderValue/ { on=1 }
         /^CF_INLINE bool __CFCSetIsMemberInCompactBitmap/ { if (on) done=1; on=0 }
         on
         END { exit !done }' "$cfile" > "$dir/compact_bitmap.inc"
    awk '/^static uint8_t \*__CFCreateCompactBitmap\(/ { on=1 }
         /^static void __CFCSetMakeCompact\(/ { if (on) done=1; on=0 }
         on
         END { exit !done }' "$cfile" >> "$dir/compact_bitmap.inc"
    awk '/^            case __kCFCharSetClassRange:/ { on=1 }
         /^            case __kCFCharSetClassBitmap:/ { if (on) done=1; on=0 }
         on
         END { exit !done }' "$cfile" > "$dir/equal_cases.inc"
    awk '/^CFCharacterSetRef CFCharacterSetCreateWithBitmapRepresentation\(/ { on=1 }
         /^static CFMutableCharacterSetRef __CFCharacterSetCreateCopy\(/ { if (on) done=1; on=0 }
         on
         END { exit !done }' "$cfile" > "$dir/bitmap_and_invert.inc"
}

extract "$src" "$out"
common_flags=(-Wall -Wextra -Werror -Wno-unused-function -Wno-unused-parameter -I"$out" -I"$here")

echo "=== standard (-O2 -Wall -Wextra -Werror) ==="
${CC:-clang} -O2 "${common_flags[@]}" -o "$out/cfcharacterset-host" "$here/harness.c"
"$out/cfcharacterset-host"

echo "=== ubsan (-O1 -g -fsanitize=undefined -fno-sanitize-recover=all) ==="
${CC:-clang} -O1 -g -fsanitize=undefined -fno-sanitize-recover=all "${common_flags[@]}" -o "$out/cfcharacterset-host-ubsan" "$here/harness.c"
"$out/cfcharacterset-host-ubsan"

if [ "${CHECK_BASELINE:-auto}" != "0" ] && [ -z "${CFCHARACTERSET_C:-}" ]; then
    echo "=== baseline check (a6ab1e4) ==="
    if git -C "$here/../.." show a6ab1e4:CFCharacterSet.c > "$out/baseline.c" 2>/dev/null; then
        extract "$out/baseline.c" "$out/baseline"
        base_flags=(-Wall -Wextra -Werror -Wno-unused-function -Wno-unused-parameter -I"$out/baseline" -I"$here")
        ${CC:-clang} -O1 -g -fsanitize=undefined -fno-sanitize-recover=all "${base_flags[@]}" -o "$out/cfcharacterset-baseline" "$here/harness.c"
        set +e
        "$out/cfcharacterset-baseline"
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
