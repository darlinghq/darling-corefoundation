# NSMutableArray initWithObjects:count: presizing

Build nsmutablearray-presize.m against Foundation and run it under Darling (or on macOS).

It builds mutable arrays of 1000 objects through the mutable placeholder and checks contents and order, duplicates, the empty input, emptying and refilling, and growth by 5000 more objects, then prints the time of 1000 builds. The placeholder now sizes the array once with `_CFArraySetCapacity`, because `CFArrayCreateMutable` leaves the store empty until the first insert. Compare the TIME line before and after the change.
