// CFLAGS: -framework CoreFoundation
// Comparing without case does not stop at a 0 unit. Expected values: macOS 26.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int failures;

static void check(const char *what, const UniChar *first, CFIndex firstLength, const UniChar *second,
                  CFIndex secondLength, CFComparisonResult expected) {
    CFStringRef a = CFStringCreateWithCharacters(NULL, first, firstLength);
    CFStringRef b = CFStringCreateWithCharacters(NULL, second, secondLength);
    CFComparisonResult result =
        CFStringCompareWithOptions(a, b, CFRangeMake(0, firstLength), kCFCompareCaseInsensitive);
    if (result != expected) {
        printf("FAIL %s: %ld, expected %ld\n", what, (long) result, (long) expected);
        failures++;
    }
    CFRelease(b);
    CFRelease(a);
}

#define UNITS(...) (const UniChar[]) { __VA_ARGS__ }, sizeof((UniChar[]) { __VA_ARGS__ }) / sizeof(UniChar)

int main(void) {
    check("differ after 0", UNITS('a', 0, 'b'), UNITS('a', 0, 'c'), kCFCompareLessThan);
    check("other order", UNITS('a', 0, 'c'), UNITS('a', 0, 'b'), kCFCompareGreaterThan);
    check("case differs too", UNITS('a', 0, 'b'), UNITS('A', 0, 'C'), kCFCompareLessThan);
    check("only case differs", UNITS('a', 0, 'b'), UNITS('A', 0, 'B'), kCFCompareEqualTo);
    check("longer by a 0", UNITS('a', 'b'), UNITS('a', 'b', 0), kCFCompareLessThan);
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
