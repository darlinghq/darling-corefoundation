# Constants defined by swift-corelibs-foundation

Build `open-source-constants.c` against CoreFoundation and run it under Darling. It looks up `_kCFStringFormatMetadataArgumentNumberKey`, `kCFURLKeysOfUnsetValuesKey`, `kCFURLApplicationIsScriptableKey` and the four `kCFURLFileProtection*` constants by name with `dlsym`, and checks that each is a CFString with the value swift-corelibs-foundation gives it.

Before the change none of the names resolves; after it all seven pass.
