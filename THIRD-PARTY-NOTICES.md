# Third-party notices

## swift-corelibs-foundation

The ICU pattern builder for `CFDateFormatterCreateISO8601Formatter`
(`__CFDateFormatterCreateISO8601Pattern` in `CFDateFormatter.c`) follows the
structure of `__createISO8601FormatString` in swift-corelibs-foundation.

- Source: https://github.com/swiftlang/swift-corelibs-foundation
- License: Apache License 2.0 with Runtime Library Exception
- Copyright (c) 2014 - 2022 Apple Inc. and the Swift project authors

## swift-corelibs-foundation (character clusters)

`CFString.c`, from "Pictographic Sequences" to `CFStringGetRangeOfCharacterClusterAtIndex`, comes
from `CoreFoundation/String.subproj/CFString.c` of swift-corelibs-foundation.

- Source: https://github.com/swiftlang/swift-corelibs-foundation
- Version: bec43f6507ca3f8373b51e97b1cfb80b58ce8845
- Copyright (c) 2014-2019 Apple Inc. and the Swift project authors
- License: Apache License 2.0 with Runtime Library Exception (https://swift.org/LICENSE.txt)
- Modified: the test for an Objective-C string uses the type ID of this CoreFoundation

## swift-corelibs-foundation (CFURLComponents)

`CFURLComponents.c`, `CFURLComponents_URIParser.c`, `CFURLComponents.h`,
`CFURLComponents_Internal.h` and `CFOverflow.h` are compiled unmodified from the
`submodules/swift-corelibs-foundation` checkout (Darling's fork of
https://github.com/swiftlang/swift-corelibs-foundation).

- Copyright (c) 2014-2019 Apple Inc. and the Swift project authors
- Licensed under the Apache License v2.0 with Runtime Library Exception
- License: https://swift.org/LICENSE.txt
- Contributors: https://swift.org/CONTRIBUTORS.txt

The notices in each source file are kept as they are. `cfurlcomponents-shim/`
contains only Darling's own glue (a runtime header and the class
registration call).
