# CFDictionary values of other dictionaries

Build cfdictionary-values.m against Foundation and CoreFoundation and run it under Darling (or on macOS, where it passes). It calls `CFDictionaryContainsValue` and `CFDictionaryGetCountOfValue` on empty and constant dictionary literals, on a subclass of NSDictionary, and on ordinary dictionaries.

Without the fix they raise for the literals and the subclass, which don't respond to `containsObject:` and `countForObject:`.
