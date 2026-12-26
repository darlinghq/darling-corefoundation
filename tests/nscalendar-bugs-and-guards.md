# NSCalendar bug fixes and guards

Guest test: `tests/nscalendar-bugs-and-guards.m`
Host test: `tests/nscalendar-host/run.sh`

Covers:
- `_NSPlaceholderCalendar` singleton using `SINGLETON_RR()` plus `isEqual:`/`hash` overrides so `retain`/`release`/`dealloc`/`isEqual:`/`hash` on the placeholder do not invoke `CFRelease` or recurse through `CFEqual`/`CFHash` (host + guest).
- Signed nanosecond/millisecond conversion in `makeCFCalendarComponentVector` (fixing unsigned division of negative values with `NSEC_PER_MSEC`; narrowed to `int` like other fields for ICU `ucal`) and explicit signed multiplication in `componentsFromVector` (host + guest for adding).
- Initializing only `v[0..count-1]` in `makeCFCalendarComponentsVector`.
- Passing `count` instead of `strlen(format)` in `dateByAddingComponents:toDate:options:` and short-circuiting empty components (host + guest).
- Guarding `date == nil` and writing `*datep` only on success in `rangeOfUnit:startDate:interval:forDate:`, plus `date == nil` guards in `ordinalityOfUnit:inUnit:forDate:` and `rangeOfUnit:inUnit:forDate:` (host + guest; CF-failure case host-only).
- Falling back to `CFLocaleCopyCurrent()` (with balanced `CFRelease` and NULL guard) on `setLocale:nil` (host + guest).
- Guarding `ident == nil` in `initWithCalendarIdentifier:` (host + guest), validating `NSString`/`NSLocale`/`NSTimeZone` types in `initWithCoder:` (host), guarding `NULL` identifier/copy/locale/timeZone in `copyWithZone:` (host), and adding `other == self` / `other == nil` checks in `isEqual:` (host + guest).
