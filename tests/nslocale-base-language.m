// QUIRK test (inference tier) for +[NSLocale baseLanguageFromLanguage:] (see the note in NSLocale.m):
// the result is the canonical language code of a BCP 47 tag or locale identifier; nil gives nil. MRC.
#import <Foundation/Foundation.h>
#include <stdio.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)

@interface NSLocale (B13Base)
+ (NSString *)baseLanguageFromLanguage:(NSString *)language;
@end

// GARBAGE: CoreFoundation returns nil for an unparseable identifier (observed in the guest; its behavior, not a spec).
#define GARBAGE nil
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(NSString *in, NSString *want) {
    NSString *got = [NSLocale baseLanguageFromLanguage:in];
    CHECK((got == nil && want == nil) || [got isEqual:want], "%s -> got %s, expected %s", [[in description] UTF8String],
          [[got description] UTF8String], [[want description] UTF8String]);
}

int main(void) {
    @autoreleasepool {
        CHECK([NSLocale respondsToSelector:@selector(baseLanguageFromLanguage:)], "selector missing");
        expect(@"kk", @"kk");
        expect(@"en-US", @"en");
        expect(@"zh-Hans", @"zh");
        expect(@"pt_BR", @"pt");
        expect(@"iw", @"he");
        expect(@"zh-Hant-TW", @"zh");
        expect(@"sr-Latn", @"sr");
        expect(@"", nil);
        expect(@"@@@", GARBAGE);
        expect(nil, nil);
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
