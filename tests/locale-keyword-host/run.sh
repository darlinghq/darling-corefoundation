#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Host test (Linux, system ICU, ASan) for the keyword value and variant buffers of CFLocaleIdentifier.c and CFLocale.c.
# Usage: run.sh [scratch-dir]
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

# one function definition, from its first line to the closing brace in column 1
extract() {
    awk -v start="$1" 'index($0, start) && !/;[[:space:]]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$here/../../$2" | grep . ||
        { echo "not found: $1 in $2" >&2; exit 1; }
}
{
    extract 'static void _AppendKeyValueString(' CFLocaleIdentifier.c
    extract 'CFDictionaryRef CFLocaleCreateComponentsFromLocaleIdentifier(' CFLocaleIdentifier.c
    extract 'static int CompareLocaleToLegacyCodesEntries(' CFLocaleIdentifier.c
    extract 'Boolean CFLocaleGetLanguageRegionEncodingForLocaleIdentifier(' CFLocaleIdentifier.c
    extract 'static bool __CFLocaleCopyICUKeyword(' CFLocale.c
} > "$out/body.inc"

# shellcheck disable=SC2046
# a stray zero byte on the stack would hide a missing terminator
${CC:-clang} -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -ftrivial-auto-var-init=pattern -I"$out" -o "$out/locale-keyword-host" \
    "$here/harness.c" $(pkg-config --cflags --libs icu-uc)
ASAN_OPTIONS=detect_leaks=0 "$out/locale-keyword-host"
