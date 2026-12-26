#!/usr/bin/env bash
set -euo pipefail

here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
repo=$(cd -- "$here/../.." && pwd)
fixed_src=${CFBPLIST_C:-$repo/CFBinaryPList.c}
out=${CFBPLIST_OUT:-/tmp/claude/cfbplist-host}
mkdir -p "$out/hdr/CoreFoundation"

for h in CFString CFNumber CFDate CFData CFError CFArray CFDictionary CFSet CFPropertyList CFByteOrder CFRuntime CFUUID CFStream; do
    : > "$out/hdr/CoreFoundation/$h.h"
done
: > "$out/CFInternal.h"

cc=${CC:-clang}
common=(-I"$out/hdr" -I"$here" -fblocks -DDEPLOYMENT_TARGET_MACOSX=1 -include "$here/mock.h")

compile_and_run() {
    local label=$1 src=$2 mode=$3 extra_args=$4
    local flags=(-Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare -Wno-unused-but-set-global)
    if [ "$mode" = "asan" ]; then
        flags+=(-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all)
    else
        flags+=(-O2)
    fi
    cp "$src" "$out/$label-src.c"
    "$cc" "${flags[@]}" "${common[@]}" -DCFBPLIST_MOCK_REDIRECT_ALLOC -c "$out/$label-src.c" -o "$out/$label-$mode.bplist.o"
    "$cc" "${flags[@]}" "${common[@]}" -c "$here/mock_core.c" -o "$out/$label-$mode.core.o"
    "$cc" "${flags[@]}" "${common[@]}" -c "$here/mock_col.c" -o "$out/$label-$mode.col.o"
    "$cc" "${flags[@]}" "${common[@]}" -c "$here/harness.c" -o "$out/$label-$mode.harness.o"
    "$cc" "${flags[@]}" "${common[@]}" -c "$here/bench_main.c" -o "$out/$label-$mode.main.o"
    "$cc" "${flags[@]}" "$out/$label-$mode.bplist.o" "$out/$label-$mode.core.o" "$out/$label-$mode.col.o" "$out/$label-$mode.harness.o" "$out/$label-$mode.main.o" -o "$out/$label-$mode"
    echo "=== $label ($mode) ==="
    "$out/$label-$mode" $extra_args
}

compile_and_run fixed "$fixed_src" std ""
compile_and_run fixed "$fixed_src" asan ""

if [ "${CHECK_BASELINE:-1}" = "1" ]; then
    base_src="$out/cfbplist-baseline.c"
    if [ -n "${BASELINE_C:-}" ]; then
        cp "$BASELINE_C" "$base_src"
    else
        git -C "$repo" show origin/master:CFBinaryPList.c > "$base_src"
    fi
    echo "=== baseline red check (expected FAIL) ==="
    set +e
    compile_and_run base "$base_src" std ""
    brc=$?
    set -e
    echo "baseline_rc=$brc"
    "$out/base-std" --no-perf-assert || true
    echo "=== benchmark (15-run -O2 median) ==="
    "$out/base-std" --bench
    "$out/fixed-std" --bench
fi
