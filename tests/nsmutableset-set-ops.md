# nsmutableset-set-ops

Covers `minusSet:`, `intersectSet:`, `unionSet:`, and `setSet:` on `NSMutableSet`
(`__NSCFSet` fast path) and `NSCountedSet` (category fallback), including
empty, disjoint, partial overlap, `nil`, self-aliasing (`other == self`),
immutable mutation guards, and sets larger than the 64-entry stack buffer.
Also exercises `NSPropertyListMutableContainers` binary plist dictionary
round-trip with >100 entries.
