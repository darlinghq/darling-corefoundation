# nstimezone-bugs-and-zeroalloc

Guest test for `NSTimeZone.m` fixes:

- `nil` guards in `timeZoneWithAbbreviation:`, `timeZoneWithName:`, and `timeZoneWithName:data:`.
- `+timeZoneWithName:` allocates `[self alloc]` for subclasses.
- Base `NSTimeZone` `-abbreviation`, `-hash`, `-isEqual:`, `-isEqualToTimeZone:`, and `-description`.
- Cross-class equality between `__NSTimeZone` and custom `NSTimeZone` subclasses (previously returned false `NO` via `CFEqual`/`NSObject -isEqual:`), plus `nil`-name and empty-`NSData` vs `nil`-data symmetry.
- `localizedName:locale:nil` fallback to the current locale.
- No-arg query methods on `__NSTimeZone` (`secondsFromGMT`, `abbreviation`, `isDaylightSavingTime`, `daylightSavingTimeOffset`, `nextDaylightSavingTimeTransition`, `description`).
