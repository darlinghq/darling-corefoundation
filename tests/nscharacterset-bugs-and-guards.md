# NSCharacterSet bug fixes and guards

Guest test: `tests/nscharacterset-bugs-and-guards.m`
Host test: `tests/nscharacterset-host/run.sh`

Covers:
- Guarding `string == nil` in `+[NSCharacterSet characterSetWithCharactersInString:]` (host + guest; crash-avoidance guard returning `nil`, not probed against macOS `NS_ASSUME_NONNULL_BEGIN` exception vs return behavior).
- Returning `nil` from `+[NSCharacterSet characterSetWithContentsOfFile:]` when `dataWithContentsOfMappedFile:` returns `nil` (host + guest).
- `CreateCharacterSetFromArchive`: guarding `CFDataCreate == NULL`, `CFCharacterSetGetPredefined == NULL`, non-`NSString` values under `NSString` (preserving the `MC26.13` empty-string `nil` quirk, verified empty via string length), and `set == NULL` before `NSIsInverted` (host).
- Guarding `nil` arguments in `__NSCFCharacterSet`'s `formUnionWithCharacterSet:`, `formIntersectionWithCharacterSet:`, `addCharactersInString:`, `removeCharactersInString:`, and `isSupersetOfSet:` (host + guest; crash-avoidance no-op/`NO` guards, not probed against macOS).
- Adding `other == self` fast path in `-[__NSCFCharacterSet isEqual:]` (host short-circuit check + guest smoke).
