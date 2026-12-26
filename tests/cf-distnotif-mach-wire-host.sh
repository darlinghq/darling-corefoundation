#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$(mktemp /tmp/cf-distnotif-mach-wire-host.XXXXXX)"
trap 'rm -f "$OUT"' EXIT
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$ROOT/include" "$ROOT/tests/cf-distnotif-mach-wire-host.c" -o "$OUT"
"$OUT"
