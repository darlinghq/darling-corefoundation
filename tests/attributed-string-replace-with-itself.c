// A mutable attributed string can replace a part of itself with itself, or take its own attributes. CoreFoundation of macOS 26.7.3 fails this test:
// it answers with attribute ranges past the end of the string.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;

// "abc" with k=v on "b"
static CFMutableAttributedStringRef make(void)
{
    CFMutableAttributedStringRef s = CFAttributedStringCreateMutable(NULL, 0);
    CFAttributedStringReplaceString(s, CFRangeMake(0, 0), CFSTR("abc"));
    CFAttributedStringSetAttribute(s, CFRangeMake(1, 1), CFSTR("k"), CFSTR("v"));
    return s;
}

// Compares the characters, and one mark for each: + with the attribute, - without
static void checkString(int line, CFAttributedStringRef s, const char *text, const char *marks)
{
    char got[64] = "", gotMarks[64] = "";
    CFStringGetCString(CFAttributedStringGetString(s), got, sizeof(got), kCFStringEncodingUTF8);
    CFIndex length = CFAttributedStringGetLength(s);
    for (CFIndex i = 0; i < length && i < 63; i++)
    {
        CFRange range = { -1, -1 };
        CFTypeRef value = CFAttributedStringGetAttribute(s, i, CFSTR("k"), &range);
        gotMarks[i] = value != NULL && CFEqual(value, CFSTR("v")) ? '+' : '-';
        if (range.location > i || range.location + range.length <= i || range.location + range.length > length)
        {
            printf("FAIL line %d: range %ld+%ld at %ld\n", line, (long)range.location, (long)range.length, (long)i);
            failures++;
        }
    }
    if (strcmp(got, text) != 0 || strcmp(gotMarks, marks) != 0)
    {
        printf("FAIL line %d: %s %s, expected %s %s\n", line, got, gotMarks, text, marks);
        failures++;
    }
}
#define SHOWS(s, text, marks) checkString(__LINE__, s, text, marks)

int main(void)
{
    CFMutableAttributedStringRef s = make();
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(3, 0), s);
    SHOWS(s, "abcabc", "-+--+-");
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(6, 0), s);
    SHOWS(s, "abcabcabcabc", "-+--+--+--+-");
    CFRelease(s);

    s = make();
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(0, 0), s);
    SHOWS(s, "abcabc", "-+--+-");
    CFRelease(s);

    s = make();
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(1, 1), s);
    SHOWS(s, "aabcc", "--+--");
    CFRelease(s);

    s = make();
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(0, 3), s);
    SHOWS(s, "abc", "-+-");
    CFRelease(s);

    // Attributes that belong to the string itself, set over several of its runs
    s = make();
    CFAttributedStringSetAttributes(s, CFRangeMake(1, 2), CFAttributedStringGetAttributes(s, 1, NULL), false);
    SHOWS(s, "abc", "-++");
    CFAttributedStringSetAttributes(s, CFRangeMake(0, 3), CFAttributedStringGetAttributes(s, 0, NULL), true);
    SHOWS(s, "abc", "---");
    CFRelease(s);

    // Another string still works.
    CFMutableAttributedStringRef other = make();
    s = make();
    CFAttributedStringReplaceAttributedString(s, CFRangeMake(2, 1), other);
    SHOWS(s, "ababc", "-+-+-");
    SHOWS(other, "abc", "-+-");
    CFRelease(s);
    CFRelease(other);

    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
