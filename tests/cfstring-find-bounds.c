// CFLAGS: -framework CoreFoundation
// A 0 unit in the string to find must not match past the end of the searched string. macOS 26 does answer a range that
// leaves the string for the first four cases; this one does not, whatever way the strings are stored.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int failures;

static void check(const char *what, const UniChar *text, CFIndex length, const UniChar *find, CFIndex findLength,
                  CFStringCompareFlags options, CFIndex location, CFIndex found) {
    // NoCopy keeps UTF-16 storage.
    CFStringRef string = CFStringCreateWithCharactersNoCopy(NULL, text, length, kCFAllocatorNull);
    CFStringRef sought = CFStringCreateWithCharactersNoCopy(NULL, find, findLength, kCFAllocatorNull);
    CFRange range = CFRangeMake(-1, 0);
    CFStringFindWithOptions(string, sought, CFRangeMake(0, length), options, &range);
    if (range.location != location || range.length != found) {
        printf("FAIL %s: %ld,%ld, expected %ld,%ld\n", what, (long) range.location, (long) range.length,
               (long) location, (long) found);
        failures++;
    }
    CFRelease(sought);
    CFRelease(string);
}

#define UNITS(...) (const UniChar[]) { __VA_ARGS__ }, sizeof((UniChar[]) { __VA_ARGS__ }) / sizeof(UniChar)

int main(void) {
    check("0 after the last unit", UNITS('a', 'b', 'c'), UNITS('c', 0), kCFCompareNonliteral, -1, 0);
    check("two 0 units", UNITS('a', 'b', 0), UNITS(0, 0), kCFCompareNonliteral, -1, 0);
    check("ignoring case", UNITS('a'), UNITS('A', 0), kCFCompareCaseInsensitive, -1, 0);
    check("backwards", UNITS('a', 'b'), UNITS('b', 0), kCFCompareNonliteral | kCFCompareBackwards, -1, 0);
    check("0 in the string", UNITS('a', 'b', 0), UNITS('b', 0), kCFCompareNonliteral, 1, 2);
    check("0 inside", UNITS('a', 0, 'b'), UNITS(0, 'b'), kCFCompareNonliteral, 1, 2);
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
