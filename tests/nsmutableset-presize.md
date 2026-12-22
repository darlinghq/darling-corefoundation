# NSMutableSet setWithArray: presizing

Build nsmutableset-presize.m against Foundation and run it under Darling (or on macOS).

It builds `[NSMutableSet setWithArray:]` from 1000 distinct strings, checks the count, membership, duplicates, the empty input, emptying and refilling, and growth by 5000 more objects, then prints the time of 1000 builds. The mutable placeholder now sizes the set once with `_CFSetSetCapacity`, because `CFSetCreateMutable` ignores its capacity, so the set no longer rehashes at each bucket size while the objects are added. Compare the TIME line before and after the change.
