# NSLocale bug fixes and guards

Guest test: `tests/nslocale-bugs-and-guards.m`
Host test: `tests/nslocale-host/run.sh`

Covers:
- `_NSPlaceholderLocale` inheriting from `NSLocale` (not `__NSCFLocale`) with `SINGLETON_RR()`, `_isDeallocating`, `_tryRetain`, `isEqual:`, `hash`, and `initWithLocaleIdentifier:` so placeholder messages never invoke `CFRelease` or recurse through `CFEqual`/`CFHash` (host + guest).
- Guarding `identifier == nil` in `localeWithLocaleIdentifier:` and `_NSPlaceholderLocale -initWithLocaleIdentifier:` (host + guest) and in `__NSCFLocale -initWithLocaleIdentifier:` (host) before calling `CFLocaleCreate`.
- `NSLocale -initWithCoder:`: hoisting `objc_lookUpClass("NSString")` and calling `[self release]` on non-keyed coders and invalid identifiers so subclasses do not leak while placeholder release remains a no-op (host).
- `NSLocale -isEqual:`: adding `other == self` fast path and reflexive `a == b || [a isEqual:b]` comparison when `localeIdentifier` is `nil` (host + guest).
- `__NSCFLocale -isEqual:`: adding `other == self` fast path (host + guest).
- `mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:`: returning `nil` if `CFArrayCreate` returns `NULL` (host).
