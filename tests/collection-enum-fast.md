# collection-enum-fast

Guest test for `NSSet` and `NSDictionary`/`__NSCFDictionary` block enumeration
and `allKeys`/`allValues` fast paths.

Checks early stop, reverse-option fallback, empty and >64-entry collections,
and value consistency.
