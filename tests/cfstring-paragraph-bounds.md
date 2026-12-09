# CFString / __NSCFString line and paragraph bounds

`cfstring-paragraph-bounds.m` exercises `-[NSString getLineStart:end:contentsEnd:forRange:]`
and `-[NSString getParagraphStart:end:contentsEnd:forRange:]` on `__NSCFString`
instances created through `CFStringCreateWithCString`, `CFStringCreateCopy`, and
`CFStringCreateWithCharacters`. Build it as an Objective-C executable linked to
Foundation and CoreFoundation (without ARC) and run with the candidate
CoreFoundation library.

The test verifies ASCII `\n` and `\r\n` boundaries (including a zero-length
range inside `\r\n`), Unicode `U+2028` (Line Separator, which breaks lines but
must not break paragraphs) and `U+2029` (Paragraph Separator, which breaks both),
empty strings, `range.location == length`, `NULL` output pointers, and
out-of-bounds ranges raising without modifying caller output variables (NSRangeException;
macOS 26 raises NSInvalidArgumentException from the line method, and both macOS 10.14 and 26 let
the line method accept the two overflowing ranges, so only the paragraph method is checked for those). Success prints:

```
PASS: __NSCFString line and paragraph bounds, separators, NULL pointers, and range exceptions
```

Apple documents line and paragraph bounds semantics for `NSString`:
https://developer.apple.com/documentation/foundation/nsstring/getparagraphstart%3Aend%3Acontentsend%3Aforrange%3A

Previously `__NSCFString` did not implement
`getParagraphStart:end:contentsEnd:forRange:`, and
`getLineStart:end:contentsEnd:forRange:` cast `NSUInteger *` pointers directly to
`CFIndex *` and converted `NSRange` to `CFRange` without unsigned bounds
validation.
