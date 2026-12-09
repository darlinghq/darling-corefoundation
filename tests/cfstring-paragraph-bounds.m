// Run linked against the candidate Foundation/CoreFoundation runtime.
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <assert.h>
#include <stdio.h>

static void check_bounds(NSString *s, NSRange range, BOOL isParagraph,
                         NSUInteger expStart, NSUInteger expEnd, NSUInteger expContentsEnd)
{
    NSUInteger start = (NSUInteger)-1;
    NSUInteger end = (NSUInteger)-1;
    NSUInteger contentsEnd = (NSUInteger)-1;

    if (isParagraph)
    {
        [s getParagraphStart:&start end:&end contentsEnd:&contentsEnd forRange:range];
    }
    else
    {
        [s getLineStart:&start end:&end contentsEnd:&contentsEnd forRange:range];
    }

    assert(start == expStart);
    assert(end == expEnd);
    assert(contentsEnd == expContentsEnd);
}

static void check_oob(NSString *s, NSRange range, BOOL isParagraph)
{
    NSUInteger start = 0xDEAD1u;
    NSUInteger end = 0xDEAD2u;
    NSUInteger contentsEnd = 0xDEAD3u;
    BOOL raised = NO;

    @try
    {
        if (isParagraph)
        {
            [s getParagraphStart:&start end:&end contentsEnd:&contentsEnd forRange:range];
        }
        else
        {
            [s getLineStart:&start end:&end contentsEnd:&contentsEnd forRange:range];
        }
    }
    @catch (NSException *e)
    {
        // macOS 10.14.4 raises NSRangeException for both methods; macOS 26.7.3 raises it for
        // the paragraph method and NSInvalidArgumentException for the line method.
        raised = [[e name] isEqualToString:NSRangeException] ||
                 (!isParagraph && [[e name] isEqualToString:NSInvalidArgumentException]);
    }

    assert(raised);
    assert(start == 0xDEAD1u);
    assert(end == 0xDEAD2u);
    assert(contentsEnd == 0xDEAD3u);
}

static void check_null_pointers(NSString *s, NSRange range, BOOL isParagraph,
                                NSUInteger expStart, NSUInteger expEnd, NSUInteger expContentsEnd)
{
    NSUInteger start = (NSUInteger)-1;
    NSUInteger end = (NSUInteger)-1;
    NSUInteger contentsEnd = (NSUInteger)-1;

    if (isParagraph)
    {
        [s getParagraphStart:&start end:NULL contentsEnd:NULL forRange:range];
        [s getParagraphStart:NULL end:&end contentsEnd:NULL forRange:range];
        [s getParagraphStart:NULL end:NULL contentsEnd:&contentsEnd forRange:range];
        [s getParagraphStart:NULL end:NULL contentsEnd:NULL forRange:range];
    }
    else
    {
        [s getLineStart:&start end:NULL contentsEnd:NULL forRange:range];
        [s getLineStart:NULL end:&end contentsEnd:NULL forRange:range];
        [s getLineStart:NULL end:NULL contentsEnd:&contentsEnd forRange:range];
        [s getLineStart:NULL end:NULL contentsEnd:NULL forRange:range];
    }

    assert(start == expStart);
    assert(end == expEnd);
    assert(contentsEnd == expContentsEnd);
}

static CFStringRef create_heap_copy_from_cstr(const char *cstr)
{
    CFMutableStringRef mut = CFStringCreateMutable(kCFAllocatorDefault, 0);
    assert(mut != NULL);
    CFStringAppendCString(mut, cstr, kCFStringEncodingUTF8);
    CFStringRef copy = CFStringCreateCopy(kCFAllocatorDefault, mut);
    CFRelease(mut);
    assert(copy != NULL);
    return copy;
}

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];

    // 1. ASCII '\n' via CFStringCreateWithCString and CFStringCreateCopy
    CFStringRef cfAscii = CFStringCreateWithCString(kCFAllocatorDefault, "alpha\nbeta\ngamma", kCFStringEncodingUTF8);
    CFStringRef cfAsciiCopy = CFStringCreateCopy(kCFAllocatorDefault, cfAscii);
    assert(cfAscii != NULL && cfAsciiCopy != NULL);

    NSString *asciiStrings[2];
    asciiStrings[0] = (NSString *)cfAscii;
    asciiStrings[1] = (NSString *)cfAsciiCopy;
    for (int i = 0; i < 2; i++)
    {
        NSString *s = asciiStrings[i];
        check_bounds(s, NSMakeRange(1, 2), NO, 0, 6, 5);
        check_bounds(s, NSMakeRange(1, 2), YES, 0, 6, 5);
        check_bounds(s, NSMakeRange(6, 0), NO, 6, 11, 10);
        check_bounds(s, NSMakeRange(6, 0), YES, 6, 11, 10);
        check_bounds(s, NSMakeRange(12, 2), NO, 11, 16, 16);
        check_bounds(s, NSMakeRange(12, 2), YES, 11, 16, 16);
        check_bounds(s, NSMakeRange(2, 6), NO, 0, 11, 10);
        check_bounds(s, NSMakeRange(2, 6), YES, 0, 11, 10);

        check_null_pointers(s, NSMakeRange(1, 2), NO, 0, 6, 5);
        check_null_pointers(s, NSMakeRange(1, 2), YES, 0, 6, 5);

        // OOB and overflow cases on length 16
        NSRange oobRanges[5];
        oobRanges[0] = NSMakeRange(17, 0);
        oobRanges[1] = NSMakeRange(16, 1);
        oobRanges[2] = NSMakeRange(10, 7);
        oobRanges[3] = NSMakeRange(NSUIntegerMax, 1);
        oobRanges[4] = NSMakeRange(1, NSUIntegerMax);
        for (int j = 0; j < 5; j++)
        {
            // macOS (10.14.4 and 26.7.3) lets the line method through for the two overflowing
            // ranges (it logs a warning and answers values); only the paragraph method raises.
            if (j < 3)
                check_oob(s, oobRanges[j], NO);
            check_oob(s, oobRanges[j], YES);
        }
    }
    CFRelease(cfAsciiCopy);
    CFRelease(cfAscii);

    // 2. ASCII '\r\n' including range inside CRLF and range.location == length
    CFStringRef cfCrlf = create_heap_copy_from_cstr("one\r\ntwo\r\n");
    NSString *crlfStr = (NSString *)cfCrlf;
    check_bounds(crlfStr, NSMakeRange(0, 1), NO, 0, 5, 3);
    check_bounds(crlfStr, NSMakeRange(0, 1), YES, 0, 5, 3);
    check_bounds(crlfStr, NSMakeRange(4, 0), NO, 0, 5, 3);
    check_bounds(crlfStr, NSMakeRange(4, 0), YES, 0, 5, 3);
    check_bounds(crlfStr, NSMakeRange(5, 2), NO, 5, 10, 8);
    check_bounds(crlfStr, NSMakeRange(5, 2), YES, 5, 10, 8);
    check_bounds(crlfStr, NSMakeRange(10, 0), NO, 10, 10, 10);
    check_bounds(crlfStr, NSMakeRange(10, 0), YES, 10, 10, 10);
    CFRelease(cfCrlf);

    // 3. Unicode U+2028 (Line Separator: breaks line, NOT paragraph) and U+2029 (Paragraph Separator: breaks both)
    CFStringRef cfUnicode = CFStringCreateWithCString(kCFAllocatorDefault, "aa\xe2\x80\xa8" "bb\xe2\x80\xa9" "cc", kCFStringEncodingUTF8);
    CFStringRef cfUnicodeCopy = CFStringCreateCopy(kCFAllocatorDefault, cfUnicode);
    assert(cfUnicode != NULL && cfUnicodeCopy != NULL);
    NSString *unicodeStr = (NSString *)cfUnicodeCopy;

    check_bounds(unicodeStr, NSMakeRange(1, 0), NO, 0, 3, 2);
    check_bounds(unicodeStr, NSMakeRange(1, 0), YES, 0, 6, 5);
    check_bounds(unicodeStr, NSMakeRange(3, 1), NO, 3, 6, 5);
    check_bounds(unicodeStr, NSMakeRange(3, 1), YES, 0, 6, 5);
    check_bounds(unicodeStr, NSMakeRange(6, 1), NO, 6, 8, 8);
    check_bounds(unicodeStr, NSMakeRange(6, 1), YES, 6, 8, 8);

    check_null_pointers(unicodeStr, NSMakeRange(3, 1), NO, 3, 6, 5);
    check_null_pointers(unicodeStr, NSMakeRange(3, 1), YES, 0, 6, 5);

    CFRelease(cfUnicodeCopy);
    CFRelease(cfUnicode);

    // 4. UTF-16 UniChar storage with U+2028 and U+2029
    const UniChar chars16[6] = { 'a', 0x00e9, 0x2028, 'b', 0x2029, 'c' };
    CFStringRef cfUtf16 = CFStringCreateWithCharacters(kCFAllocatorDefault, chars16, 6);
    assert(cfUtf16 != NULL);
    NSString *utf16Str = (NSString *)cfUtf16;
    check_bounds(utf16Str, NSMakeRange(1, 1), NO, 0, 3, 2);
    check_bounds(utf16Str, NSMakeRange(1, 1), YES, 0, 5, 4);
    check_bounds(utf16Str, NSMakeRange(3, 1), NO, 3, 5, 4);
    check_bounds(utf16Str, NSMakeRange(3, 1), YES, 0, 5, 4);
    check_bounds(utf16Str, NSMakeRange(5, 1), NO, 5, 6, 6);
    check_bounds(utf16Str, NSMakeRange(5, 1), YES, 5, 6, 6);
    CFRelease(cfUtf16);

    // 5. Empty string and range.location == length without trailing newline
    CFStringRef cfEmpty = create_heap_copy_from_cstr("");
    NSString *emptyStr = (NSString *)cfEmpty;
    check_bounds(emptyStr, NSMakeRange(0, 0), NO, 0, 0, 0);
    check_bounds(emptyStr, NSMakeRange(0, 0), YES, 0, 0, 0);
    check_oob(emptyStr, NSMakeRange(0, 1), NO);
    check_oob(emptyStr, NSMakeRange(0, 1), YES);
    check_oob(emptyStr, NSMakeRange(1, 0), NO);
    check_oob(emptyStr, NSMakeRange(1, 0), YES);
    check_oob(emptyStr, NSMakeRange(NSUIntegerMax, 1), YES);
    CFRelease(cfEmpty);

    CFStringRef cfNoNl = CFStringCreateWithCString(kCFAllocatorDefault, "xyz", kCFStringEncodingUTF8);
    assert(cfNoNl != NULL);
    NSString *noNlStr = (NSString *)cfNoNl;
    check_bounds(noNlStr, NSMakeRange(3, 0), NO, 0, 3, 3);
    check_bounds(noNlStr, NSMakeRange(3, 0), YES, 0, 3, 3);
    CFRelease(cfNoNl);

    [pool drain];
    puts("PASS: __NSCFString line and paragraph bounds, separators, NULL pointers, and range exceptions");
    return 0;
}
