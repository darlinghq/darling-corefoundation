# The development region as a localization

Build BundleDevelopmentRegion.c against CoreFoundation twice, once against the macOS 13 SDK or later (e.g. `-target x86_64-apple-macos13`, or `-Wl,-platform_version,macos,10.9,13.0`) and once against an older one (`-Wl,-platform_version,macos,10.9,12.0`), and run both under Darling with a preferred language other than Spanish or Chinese. Each creates two bundles in a mkdtemp directory under /tmp, both with `es.lproj` and `zh-Hans.lproj` string tables and English as the development region, one of them also with an empty `Base.lproj`, and removes them at the end.

Checks:
1. Without `Base.lproj`, a program built against the macOS 13 SDK or later sees English among the bundle's localizations (`CFBundleCopyBundleLocalizations`), and `CFBundleCopyLocalizedString` gives the key back; a program built against an older SDK does not see English and gets the string of the first localization.
2. With `Base.lproj`, English is a localization and the key comes back for both.

This is what black-box probes showed on macOS 26.7.3 (the split is between the macOS 12 and 13 SDKs) and on macOS 10.14.4 (always the older behaviour). Before the change the build against the new SDK fails check 1.
