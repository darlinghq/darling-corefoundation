# NSArray initWithObject:

Build nsarray-init-with-object.m against Foundation/CoreFoundation (manual retain/release) and run it under Darling. Covers:

- `[[NSArray alloc] initWithObject:obj]` returns an immutable single-element array retaining `obj` and releasing it on dealloc.
- `[[NSMutableArray alloc] initWithObject:obj]` returns a mutable single-element array supporting `addObject:` and `removeObjectAtIndex:`.
- `[[NSArray alloc] initWithObject:nil]` and `[[NSMutableArray alloc] initWithObject:nil]` raise `NSInvalidArgumentException`.
- A custom `NSArray` subclass implementing only `initWithObjects:count:` delegates properly from `initWithObject:`, and releases `self` without invoking `initWithObjects:count:` when given `nil`.
