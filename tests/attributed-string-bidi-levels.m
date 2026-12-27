// CFAttributedStringGetBidiLevelsAndResolvedDirections: levels and paragraph directions as measured on macOS 26.7.3.
// The test also passes on macOS.
// Build: clang attributed-string-bidi-levels.m -framework Foundation
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

extern bool CFAttributedStringGetBidiLevelsAndResolvedDirections(CFAttributedStringRef, CFRange, int8_t, uint8_t *, uint8_t *);

// A writing direction (-1 for none) covers `length` characters from `start`.
static const struct {
    NSString *text;
    int base, start, length, direction, result;
    const char *levels, *directions;
} cases[] = {
    {@"ab\n\u05d0\u05d1", -1, 0, 0, -1, 1, "00011", "00011"},
    {@"ab\n\u05d0\u05d1", 0, 0, 0, -1, 1, "00011", "00000"},
    {@"ab\n\u05d0\u05d1", 1, 0, 0, -1, 1, "22111", "11111"},
    {@"\u05d0\u05d1\nab", -1, 0, 0, -1, 1, "11100", "11100"},
    {@"\u05d0\u05d1\nab", 0, 0, 0, -1, 1, "11000", "00000"},
    {@"\u05d0\u05d1\nab", 1, 0, 0, -1, 1, "11122", "11111"},
    {@"12\n\u05d0\u05d1", -1, 0, 0, -1, 1, "00011", "00011"},
    {@"12\n\u05d0\u05d1", 0, 0, 0, -1, 1, "00011", "00000"},
    {@"12\n\u05d0\u05d1", 1, 0, 0, -1, 1, "22111", "11111"},
    {@"ab\n\n\u05d0\u05d1\n", -1, 0, 0, -1, 1, "0000111", "0000111"},
    {@"ab\n\n\u05d0\u05d1\n", 0, 0, 0, -1, 1, "0000110", "0000000"},
    {@"ab\n\n\u05d0\u05d1\n", 1, 0, 0, -1, 1, "2211111", "1111111"},
    {@"ab\u2029\u05d0\u05d1", -1, 0, 0, -1, 1, "00011", "00011"},
    {@"ab\u2029\u05d0\u05d1", 0, 0, 0, -1, 1, "00011", "00000"},
    {@"ab\u2029\u05d0\u05d1", 1, 0, 0, -1, 1, "22111", "11111"},
    {@"ab\u2028\u05d0\u05d1", -1, 0, 0, -1, 1, "00011", "00000"},
    {@"ab\u2028\u05d0\u05d1", 0, 0, 0, -1, 1, "00011", "00000"},
    {@"ab\u2028\u05d0\u05d1", 1, 0, 0, -1, 1, "22111", "11111"},
    {@"ab\r\n\u05d0\u05d1", -1, 0, 0, -1, 1, "000011", "000011"},
    {@"ab\r\n\u05d0\u05d1", 0, 0, 0, -1, 1, "000011", "000000"},
    {@"ab\r\n\u05d0\u05d1", 1, 0, 0, -1, 1, "221111", "111111"},
    {@"\u05d0\u05d1\t12", -1, 0, 0, -1, 1, "11122", "11111"},
    {@"\u05d0\u05d1\t12", 0, 0, 0, -1, 1, "11022", "00000"},
    {@"\u05d0\u05d1\t12", 1, 0, 0, -1, 1, "11122", "11111"},
    {@"ab (\u05d0\u05d1) cd", -1, 0, 0, -1, 1, "0000110000", "0000000000"},
    {@"ab (\u05d0\u05d1) cd", 0, 0, 0, -1, 1, "0000110000", "0000000000"},
    {@"ab (\u05d0\u05d1) cd", 1, 0, 0, -1, 1, "2211111122", "1111111111"},
    {@"\u0623\u0628 12", -1, 0, 0, -1, 1, "11122", "11111"},
    {@"\u0623\u0628 12", 0, 0, 0, -1, 1, "11122", "00000"},
    {@"\u0623\u0628 12", 1, 0, 0, -1, 1, "11122", "11111"},
    {@"12 \u05d0\u05d1 34", -1, 0, 0, -1, 1, "22111122", "11111111"},
    {@"12 \u05d0\u05d1 34", 0, 0, 0, -1, 1, "00011122", "00000000"},
    {@"12 \u05d0\u05d1 34", 1, 0, 0, -1, 1, "22111122", "11111111"},
    {@"a\u202eab\u202cc", -1, 0, 0, -1, 1, "011100", "000000"},
    {@"a\u202eab\u202cc", 0, 0, 0, -1, 1, "011100", "000000"},
    {@"a\u202eab\u202cc", 1, 0, 0, -1, 1, "233322", "111111"},
    {@"a\u2067\u05d0\u05d1\u2069c", -1, 0, 0, -1, 1, "001100", "000000"},
    {@"a\u2067\u05d0\u05d1\u2069c", 0, 0, 0, -1, 1, "001100", "000000"},
    {@"a\u2067\u05d0\u05d1\u2069c", 1, 0, 0, -1, 1, "223322", "111111"},
    {@"\u200fab", -1, 0, 0, -1, 1, "122", "111"},
    {@"\u200fab", 0, 0, 0, -1, 1, "100", "000"},
    {@"\u200fab", 1, 0, 0, -1, 1, "122", "111"},
    {@"\u200e\u05d0\u05d1", -1, 0, 0, -1, 1, "011", "000"},
    {@"\u200e\u05d0\u05d1", 0, 0, 0, -1, 1, "011", "000"},
    {@"\u200e\u05d0\u05d1", 1, 0, 0, -1, 1, "211", "111"},
    {@"a\U0001f600\u05d0\u05d1", -1, 0, 0, -1, 1, "00011", "00000"},
    {@"a\U0001f600\u05d0\u05d1", 0, 0, 0, -1, 1, "00011", "00000"},
    {@"a\U0001f600\u05d0\u05d1", 1, 0, 0, -1, 1, "21111", "11111"},
    {@"  \u05d0\u05d1  ", -1, 0, 0, -1, 1, "111111", "111111"},
    {@"  \u05d0\u05d1  ", 0, 0, 0, -1, 1, "001100", "000000"},
    {@"  \u05d0\u05d1  ", 1, 0, 0, -1, 1, "111111", "111111"},
    {@"abcd", -1, 1, 2, 0, 0, "0000", "0000"},
    {@"abcd", 0, 1, 2, 0, 0, "0000", "0000"},
    {@"abcd", 1, 1, 2, 0, 0, "2222", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", -1, 1, 2, 0, 1, "1331", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", 0, 1, 2, 0, 1, "1331", "0000"},
    {@"\u05d0\u05d1\u05d2\u05d3", 1, 1, 2, 0, 1, "1331", "1111"},
    {@"a1\u05d12", -1, 1, 2, 0, 1, "0230", "0000"},
    {@"a1\u05d12", 0, 1, 2, 0, 1, "0230", "0000"},
    {@"a1\u05d12", 1, 1, 2, 0, 1, "2232", "1111"},
    {@"abcd", -1, 1, 2, 1, 0, "0220", "0000"},
    {@"abcd", 0, 1, 2, 1, 0, "0220", "0000"},
    {@"abcd", 1, 1, 2, 1, 0, "2442", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", -1, 1, 2, 1, 1, "1111", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", 0, 1, 2, 1, 1, "1111", "0000"},
    {@"\u05d0\u05d1\u05d2\u05d3", 1, 1, 2, 1, 1, "1111", "1111"},
    {@"a1\u05d12", -1, 1, 2, 1, 1, "0212", "0000"},
    {@"a1\u05d12", 0, 1, 2, 1, 1, "0212", "0000"},
    {@"a1\u05d12", 1, 1, 2, 1, 1, "2432", "1111"},
    {@"abcd", -1, 1, 2, 2, 0, "0000", "0000"},
    {@"abcd", 0, 1, 2, 2, 0, "0000", "0000"},
    {@"abcd", 1, 1, 2, 2, 0, "2222", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", -1, 1, 2, 2, 1, "1221", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", 0, 1, 2, 2, 1, "1221", "0000"},
    {@"\u05d0\u05d1\u05d2\u05d3", 1, 1, 2, 2, 1, "1221", "1111"},
    {@"a1\u05d12", -1, 1, 2, 2, 0, "0000", "0000"},
    {@"a1\u05d12", 0, 1, 2, 2, 0, "0000", "0000"},
    {@"a1\u05d12", 1, 1, 2, 2, 0, "2222", "1111"},
    {@"abcd", -1, 1, 2, 3, 1, "0110", "0000"},
    {@"abcd", 0, 1, 2, 3, 1, "0110", "0000"},
    {@"abcd", 1, 1, 2, 3, 1, "2332", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", -1, 1, 2, 3, 1, "1111", "1111"},
    {@"\u05d0\u05d1\u05d2\u05d3", 0, 1, 2, 3, 1, "1111", "0000"},
    {@"\u05d0\u05d1\u05d2\u05d3", 1, 1, 2, 3, 1, "1111", "1111"},
    {@"a1\u05d12", -1, 1, 2, 3, 1, "0112", "0000"},
    {@"a1\u05d12", 0, 1, 2, 3, 1, "0112", "0000"},
    {@"a1\u05d12", 1, 1, 2, 3, 1, "2332", "1111"},
    {@"abcd", -1, 1, 2, 1, 0, "0220", "0000"},
    {@"abcd", 0, 1, 2, 1, 0, "0220", "0000"},
    {@"abcd", 1, 1, 2, 1, 0, "2442", "1111"},
    {@"abcd", -1, 1, 2, 3, 1, "0110", "0000"},
    {@"abcd", 0, 1, 2, 3, 1, "0110", "0000"},
    {@"abcd", 1, 1, 2, 3, 1, "2332", "1111"},
    {@"abcd", -1, 0, 4, 1, 0, "2222", "0000"},
    {@"abcd", 0, 0, 4, 1, 0, "2222", "0000"},
    {@"abcd", 1, 0, 4, 1, 0, "4444", "1111"},
    {@"abcd", -1, 1, 2, -1, 0, "0000", "0000"},
    {@"abcd", 0, 1, 2, -1, 0, "0000", "0000"},
    {@"abcd", 1, 1, 2, -1, 0, "2222", "1111"},
    {@"ab\n\u05d0\u05d1", -1, 0, 5, 1, 1, "22011", "00011"},
    {@"ab\n\u05d0\u05d1", 0, 0, 5, 1, 1, "22011", "00000"},
    {@"ab\n\u05d0\u05d1", 1, 0, 5, 1, 1, "44111", "11111"},
    {@"\u05d0\u05d1", -1, 0, 0, -1, 1, "11", "11"},
    {@"cd", -1, 0, 0, -1, 0, "00", "00"},
    {@" \u05d0\u05d1 cd\n", -1, 0, 0, -1, 1, "1111221", "1111111"},
    {@"\u05d0\u05d1", 0, 0, 0, -1, 1, "11", "00"},
    {@"cd", 0, 0, 0, -1, 0, "00", "00"},
    {@" \u05d0\u05d1 cd\n", 0, 0, 0, -1, 1, "0110000", "0000000"},
    {@"\u05d0\u05d1", 1, 0, 0, -1, 1, "11", "11"},
    {@"cd", 1, 0, 0, -1, 0, "22", "11"},
    {@" \u05d0\u05d1 cd\n", 1, 0, 0, -1, 1, "1111221", "1111111"},
    {@"a\u05d1", -2, 0, 0, -1, 1, "01", "00"},
    {@"a\u05d1", -1, 0, 0, -1, 1, "01", "00"},
    {@"a\u05d1", 0, 0, 0, -1, 1, "01", "00"},
    {@"a\u05d1", 1, 0, 0, -1, 1, "21", "11"},
    {@"a\u05d1", 2, 0, 0, -1, 1, "23", "22"},
    {@"a\u05d1", 3, 0, 0, -1, 1, "43", "33"},
    {@"a\u05d1", 4, 0, 0, -1, 1, "45", "44"},
};

static int failures;

static void expect(CFAttributedStringRef string, CFRange range, int base, int result, const char *levels, const char *directions, const char *name) {
    uint8_t foundLevels[32], foundDirections[32];
    char levelText[33] = "", directionText[33] = "";
    int found = CFAttributedStringGetBidiLevelsAndResolvedDirections(string, range, (int8_t)base, foundLevels, foundDirections);
    for (CFIndex i = 0; i < range.length; i++) {
        levelText[i] = (char)('0' + foundLevels[i]);
        directionText[i] = (char)('0' + foundDirections[i]);
    }
    if (found != result || strcmp(levelText, levels) != 0 || strcmp(directionText, directions) != 0) {
        printf("FAIL %s, base %d: %d %s %s\n", name, base, found, levelText, directionText);
        failures++;
    }
}

int main(void) {
    @autoreleasepool {
        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
            NSMutableAttributedString *string = [[NSMutableAttributedString alloc] initWithString:cases[i].text];
            if (cases[i].direction >= 0)
                [string addAttribute:@"NSWritingDirection" value:@[ @(cases[i].direction) ] range:NSMakeRange(cases[i].start, cases[i].length)];
            expect((CFAttributedStringRef)string, CFRangeMake(0, [string length]), cases[i].base, cases[i].result, cases[i].levels, cases[i].directions, [cases[i].text UTF8String]);
            [string release];
        }

        // A paragraph style does not count.
        NSMutableAttributedString *styled = [[[NSMutableAttributedString alloc] initWithString:@"abc" attributes:@{ @"NSParagraphStyle": @"any" }] autorelease];
        expect((CFAttributedStringRef)styled, CFRangeMake(0, 3), -1, 0, "000", "000", "styled");
        expect((CFAttributedStringRef)styled, CFRangeMake(0, 3), 1, 0, "222", "111", "styled");

        // Only the first direction of several counts; measured for "abcd", here as a range of a longer text.
        NSMutableAttributedString *string = [[[NSMutableAttributedString alloc] initWithString:@"xabcdx"] autorelease];
        [string addAttribute:@"NSWritingDirection" value:@[ @3, @2 ] range:NSMakeRange(2, 2)];
        expect((CFAttributedStringRef)string, CFRangeMake(1, 4), 0, 1, "0110", "0000", "two directions");

        uint8_t values[2] = {9, 9};
        string = [[[NSMutableAttributedString alloc] initWithString:@"a\u05d1"] autorelease];
        if (CFAttributedStringGetBidiLevelsAndResolvedDirections((CFAttributedStringRef)string, CFRangeMake(0, 2), -1, NULL, values) || values[0] != 9) {
            printf("FAIL no levels\n");
            failures++;
        }
        if (!CFAttributedStringGetBidiLevelsAndResolvedDirections((CFAttributedStringRef)string, CFRangeMake(0, 2), -1, values, NULL) || values[0] != 0 || values[1] != 1) {
            printf("FAIL no directions\n");
            failures++;
        }
        if (CFAttributedStringGetBidiLevelsAndResolvedDirections((CFAttributedStringRef)string, CFRangeMake(0, 0), -1, values, NULL)) {
            printf("FAIL empty range\n");
            failures++;
        }
    }
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
