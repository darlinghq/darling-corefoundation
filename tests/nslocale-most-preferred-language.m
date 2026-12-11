// QUIRK test (inference tier) for +[NSLocale mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:]
// (see the QUIRK note in NSLocale.m): literal expectations for the best match; nil preferences use the user's
// languages; an empty first array gives nil. forUsage: and options: are ignored. MRC.
#import <Foundation/Foundation.h>
#include <stdio.h>
#define printf(...) fprintf(stderr, __VA_ARGS__)

@interface NSLocale (B13Most)
+ (NSString *)mostPreferredLanguageOf:(NSArray *)available withPreferredLanguages:(NSArray *)preferred forUsage:(NSUInteger)usage options:(NSUInteger)options;
@end

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void expect(NSArray *available, NSArray *preferred, NSString *want) {
    NSString *got = [NSLocale mostPreferredLanguageOf:available withPreferredLanguages:preferred forUsage:0 options:0];
    CHECK((got == nil && want == nil) || [got isEqual:want], "got %s, expected %s", [[got description] UTF8String], [[want description] UTF8String]);
}

int main(void) {
    @autoreleasepool {
        CHECK([NSLocale respondsToSelector:@selector(mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:)], "selector missing");
        NSArray *avail = @[@"en", @"fr", @"de"];
        expect(avail, @[@"de", @"fr"], @"de");
        expect(avail, @[@"es", @"fr", @"en"], @"fr");
        expect(avail, @[@"fr-CA"], @"fr");
        expect(avail, @[@"ja"], @"en");   // no match: the first available entry (verified in the guest)
        NSString *def = [NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:nil forUsage:0 options:0];
        CHECK(def != nil && [avail containsObject:def], "nil preferences gave %s", [[def description] UTF8String]);
        CHECK([NSLocale mostPreferredLanguageOf:@[] withPreferredLanguages:@[@"en"] forUsage:0 options:0] == nil, "empty first array");
        CHECK([NSLocale mostPreferredLanguageOf:nil withPreferredLanguages:@[@"en"] forUsage:0 options:0] == nil, "nil first array");
        NSString *a = [NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:@[@"de"] forUsage:0 options:0];
        NSString *b = [NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:@[@"de"] forUsage:7 options:0x10];
        CHECK([a isEqual:b], "usage/options must be ignored");
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
