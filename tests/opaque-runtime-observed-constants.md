# Opaque SDK-listed constants

Build `opaque-runtime-observed-constants.c` against CoreFoundation and run it under Darling. The string constants at the end
of `CFURLConstants.c` (inference tier: names only, listed as exports in the public SDK text stub `CoreFoundation.tbd` of
Xcode's MacOSX.sdk) exist, are non-empty and are distinct. Before the change the symbols do not exist (the test does not link).
