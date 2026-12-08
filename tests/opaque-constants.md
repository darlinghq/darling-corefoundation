# Opaque constants read by other frameworks

Build `opaque-constants.c` against CoreFoundation and run it under Darling. It looks up the eight URL application and bookmark keys, the managed-preferences object name, the three web-services provider types and `kCFNumberFormatterMinGroupingDigits` (the alias of `kCFNumberFormatterMinGroupingDigitsKey`) by name with `dlsym`, and checks that each is a non-empty CFString and that all are distinct. Existence only: the strings are the constants' own names.

Before the change none of the names resolves; after it all thirteen pass.
