// CFLAGS: -framework CoreFoundation
// A composed character range holds a whole emoji sequence: a flag, a tag sequence, a skin tone with its base and
// characters that a zero width joiner joins, wherever in it the index is. Expected values: macOS 26.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

static int failures;

// ends holds the end of each range of the text, in UTF-16 units, up to the length of the text.
static void check(const char *what, const UniChar *text, CFIndex length, const CFIndex *ends) {
    CFStringRef string = CFStringCreateWithCharacters(NULL, text, length);
    CFIndex start = 0;
    for (CFIndex index = 0; index < length; index++) {
        if (index == *ends)
            start = *ends++;
        CFRange range = CFStringGetRangeOfComposedCharactersAtIndex(string, index);
        if (range.location != start || range.length != *ends - start) {
            printf("FAIL %s at %ld: %ld-%ld, expected %ld-%ld\n", what, (long) index, (long) range.location,
                   (long) (range.location + range.length), (long) start, (long) *ends);
            failures++;
        }
    }
    CFRelease(string);
}

#define CHECK(what, text, ...) \
    check(what, (const UniChar *) text, sizeof(text) / sizeof(UniChar) - 1, (const CFIndex[]) { __VA_ARGS__ })

int main(void) {
    CHECK("flag", u"a\U0001F1E9\U0001F1EAb", 1, 5, 6);
    CHECK("three flags", u"\U0001F1E9\U0001F1EA\U0001F1F7\U0001F1F4\U0001F1EB\U0001F1F7", 4, 8, 12);
    CHECK("one letter left", u"\U0001F1E9\U0001F1EA\U0001F1F7", 4, 6);
    CHECK("tag sequence", u"\U0001F3F4\U000E0067\U000E0062\U000E0065\U000E006E\U000E0067\U000E007F!", 14, 15);
    CHECK("keycap", u"1\uFE0F\u20E32", 3, 4);
    CHECK("skin tone", u"\U0001F44D\U0001F3FD\U0001F44D", 4, 6);
    CHECK("skin tone on a newer base", u"\U0001F9D1\U0001F3FD", 4);
    CHECK("family", u"\U0001F468\u200D\U0001F469\u200D\U0001F467\U0001F600", 8, 10);
    CHECK("profession", u"\U0001F469\U0001F3FF\u200D\u2708\uFE0F\U0001F600", 7, 9);
    CHECK("heart on fire", u"\u2764\uFE0F\u200D\U0001F525x", 5, 6);
    CHECK("not joined", u"\U0001F600\U0001F680", 2, 4);
    CHECK("letter with accent", u"e\u0301e", 2, 3);
    CHECK("Hangul", u"\u1112\u1161\u11AB\uD55C", 3, 4);
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
