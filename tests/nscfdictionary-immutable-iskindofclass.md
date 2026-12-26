# __NSCFDictionary immutable isKindOfClass:

Build nscfdictionary-immutable-iskindofclass.m against Foundation/CoreFoundation (manual retain/release) and run it under Darling. Covers:

- Immutable `__NSCFDictionary` instances created via `[NSDictionary dictionary]`, `dictionaryWithObject:forKey:`, `dictionaryWithObjects:forKeys:count:`, `CFDictionaryCreate`, `CFDictionaryCreateCopy`, and `copy` report `isKindOfClass:[NSMutableDictionary class] == NO`, while keeping `NSDictionary`, `NSObject`, and self-class checks `YES`, and `NSArray`/`Nil` checks `NO`.
- Mutable `__NSCFDictionary` instances created via `[NSMutableDictionary dictionary]`, `dictionaryWithObject:forKey:`, `CFDictionaryCreateMutable`, `CFDictionaryCreateMutableCopy`, and `mutableCopy` report `isKindOfClass:[NSMutableDictionary class] == YES` and remain mutable.
- `enumerateKeysAndObjectsUsingBlock:` visits all entries on empty, 1-entry, and 3-entry immutable dictionaries, honors `*stop = YES`, and still allows mutating a mutable dictionary during enumeration.

Expected pass marker: `failures=0`.
