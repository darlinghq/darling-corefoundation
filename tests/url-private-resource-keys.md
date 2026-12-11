# Private URL resource keys

Build `url-private-resource-keys.c` against CoreFoundation and run it under Darling. Each private URL resource key that
this CoreFoundation now defines (names from swift-corelibs-foundation `CFURLPriv.h`) exists, is a non-empty string, and
no two are equal. Before the change the symbols do not exist (the test does not link).
