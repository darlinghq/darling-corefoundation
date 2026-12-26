# _CFCopySystemVersionPlatformDictionary and _CFCopySystemVersionDictionaryValue

Build `system-version-platform.c` against CoreFoundation and run it under Darling. It resolves both SPIs with `dlsym`, checks that `_CFCopySystemVersionPlatformDictionary()` returns a dictionary containing non-empty `ProductVersion` and `ProductBuildVersion` strings (and non-empty `iOSSupportVersion` when present), checks that `_CFCopySystemVersionDictionaryValue()` matches `_CFCopyServerVersionDictionary() ?: _CFCopySystemVersionDictionary()` for `ProductVersion`, `ProductBuildVersion`, and `iOSSupportVersion` (returning `NULL` when optional `iOSSupportVersion` is absent), checks that a missing key and `NULL` return `NULL`, and checks that `CFCopySystemVersionString()` is non-empty and matches `_CFCopySystemVersionDictionaryValue(CFSTR("FullVersionString"))`. Output ends with `PASS: 0 failure(s)`.

Before the fix both symbols are missing and the `dlsym` check prints `MISSING` and exits 1.
