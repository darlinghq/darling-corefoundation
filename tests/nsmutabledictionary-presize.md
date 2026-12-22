# NSMutableDictionary initWithObjects:forKeys:count: presizing

Build nsmutabledictionary-presize.m against Foundation and run it under Darling (or on macOS).

It builds mutable dictionaries of 1000 keys through the mutable placeholder and checks contents, duplicate keys (the last value wins), the empty input, emptying and refilling, and growth by 5000 more keys, then prints the time of 1000 builds. The placeholder now sizes the dictionary once with `_CFDictionarySetCapacity`, because `CFDictionaryCreateMutable` ignores its capacity. Compare the TIME line before and after the change.
