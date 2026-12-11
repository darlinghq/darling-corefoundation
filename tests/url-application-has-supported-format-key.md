# _kCFURLApplicationHasSupportedFormatKey

Build `url-application-has-supported-format-key.c` against CoreFoundation and run it under Darling. The private URL key
(declared in swift-corelibs-foundation `CFURLPriv.h`) exists as a string constant, and reading it as a resource property
succeeds with no value. Before the change the symbol does not exist (the test does not link).
