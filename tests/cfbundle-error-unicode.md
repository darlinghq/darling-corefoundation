# CFBundle error Unicode escapes

Build `cfbundle-error-unicode.m` against Foundation/CoreFoundation and run it under Darling (or on macOS). It creates temporary bundles in `/tmp` covering missing executables (`CFBundleExecutableNotFoundError`), non-loadable `MH_EXECUTE` binaries (`CFBundleExecutableNotLoadableError`), foreign-architecture `MH_BUNDLE` headers (`CFBundleExecutableArchitectureMismatchError`), and non-Mach-O executables (`CFBundleExecutableLoadError`), plus `-[NSBundle loadAndReturnError:]`.

Before the fix, `CFErrorCopyDescription` and `CFErrorCopyFailureReason` (and their `NSError` equivalents) contain literal `\U201c`, `\U201d`, and `\U2019` sequences. After the fix, all strings contain actual U+201C, U+201D, and U+2019 characters with no literal `\U201` escapes.
