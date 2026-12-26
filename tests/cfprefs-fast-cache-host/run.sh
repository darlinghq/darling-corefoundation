#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Pure-C host unit test for CFPreferences fast domain cache and
# _CFStandardApplicationPreferences init race fix.
# Usage: run.sh [scratch-dir]
# Env: CFPREFS_C, CFAPPPREFS_C (alternate paths, e.g. origin/master).
set -euo pipefail
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
cfprefs=${CFPREFS_C:-$here/../../CFPreferences.c}
cfapp=${CFAPPPREFS_C:-$here/../../CFApplicationPreferences.c}
if [ $# -ge 1 ]; then
    out=$1
    mkdir -p "$out"
else
    out=$(mktemp -d)
    trap 'rm -rf "$out"' EXIT
fi

awk '
  /^static CFMutableDictionaryRef  domainCache = NULL;/ { print; next }
  /^static CFMutableDictionaryRef  domainCacheFast\[3\]/ { print; print "#define HAVE_FAST_CACHE 1"; next }
  /^typedef (uid_t|unsigned int) _CFPrefsUID;/ { print; next }
  /^static _CFPrefsUID domainCacheFastUID\[2\]/ { print; next }
  /^static Boolean domainCacheFastUIDSet\[2\]/ { print; next }
  /^static CFLock_t domainCacheLock/ { print; next }
  /^static Boolean domainCacheExitHandlerInstalled/ { print; next }
  /^static void __CFPreferencesSynchronizeAtExit\(/ { fn=1 }
  /^static inline _CFPrefsUID _CFPreferencesCurrentUID\(/ { fn=1 }
  /^static inline int _CFPreferencesFastBucket\(/ { fn=1 }
  /^static void _CFPreferencesFastCacheInsertLocked\(/ { fn=1 }
  /^static CFStringRef  _CFPreferencesCachePrefixForUserHost\(/ { fn=1 }
  /^static CFStringRef  _CFPreferencesStandardDomainCacheKey\(/ { fn=1 }
  /^static CFPreferencesDomainRef _CFPreferencesContainerDomain\(.*;$/ { print; next }
  /^static CFPreferencesDomainRef _CFPreferencesContainerDomain\(.*\{$/ { fn=1 }
  /^CFPreferencesDomainRef _CFPreferencesStandardDomain\(/ { fn=1 }
  /^static void __CFPreferencesPerformSynchronize\(/ { fn=1 }
  /^CF_PRIVATE Boolean _CFSynchronizeDomainCache\(/ { fn=1 }
  /^CF_PRIVATE void _CFPreferencesPurgeDomainCache\(/ { fn=1 }
  fn { print; if (/^}$/) fn=0 }
' "$cfprefs" > "$out/cfprefs.inc"

awk '
  /^static void _CFDestroyApplicationPreferencesNoRemove\(/ { fn=1 }
  /^static Boolean __CFAppNameIsCurrentApplication\(.*\{$/ { fn=1 }
  /^CF_PRIVATE _CFApplicationPreferences \*_CFStandardApplicationPreferences\(/ { fn=1 }
  /^void _CFDeallocateApplicationPreferences\(/ { fn=1 }
  fn { print; if (/^}$/) fn=0 }
' "$cfapp" > "$out/cfapp.inc"

${CC:-clang} -O2 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -DDEPLOYMENT_TARGET_LINUX=1 -pthread \
  -I"$out" -o "$out/cfprefs-fast-cache-host" "$here/harness.c"
"$out/cfprefs-fast-cache-host"
