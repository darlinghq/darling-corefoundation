// Copyright (C) 2026 cristim and Lubos Dolezel
//
// +[NSLocale mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:] (a private selector; see the QUIRK
// note in NSLocale.m). Expected values were observed on macOS 26.7.3 (probes vd-upstream/mac-probes/cristim/r3b/p145.m
// and p145b.m): the best entry of the first preferred language that has one; nil when none has, and for nil or empty
// lists; usage and options change nothing. MRC.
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
    CHECK((got == nil && want == nil) || [got isEqual:want], "%s in %s: got %s, expected %s", [[preferred description] UTF8String],
          [[available description] UTF8String], [[got description] UTF8String], [[want description] UTF8String]);
}

int main(void) {
    @autoreleasepool {
        CHECK([NSLocale respondsToSelector:@selector(mostPreferredLanguageOf:withPreferredLanguages:forUsage:options:)], "selector missing");
        NSArray *avail = @[@"en", @"fr", @"de"];
        expect(avail, @[@"de", @"fr"], @"de");
        expect(avail, @[@"es", @"fr", @"en"], @"fr");
        expect(avail, @[@"fr-CA"], @"fr");
        expect(avail, @[@"de-DE"], @"de");
        expect(avail, @[@"DE"], @"de");
        expect(avail, @[@"fr_FR"], @"fr");
        expect(avail, @[@"en-US", @"de"], @"en");
        expect(@[@"fr", @"en"], @[@"en", @"fr"], @"en");
        expect(@[@"en", @"fr"], @[@"ja", @"fr"], @"fr");
        // no preferred language has an entry: nothing, not the first entry
        expect(avail, @[@"ja"], nil);
        expect(@[@"fr", @"en"], @[@"ja"], nil);
        expect(@[@"Base", @"en"], @[@"ja"], nil);
        // no preferences: nothing, not the user's languages
        expect(avail, nil, nil);
        expect(avail, @[], nil);
        CHECK([NSLocale mostPreferredLanguageOf:@[] withPreferredLanguages:@[@"en"] forUsage:0 options:0] == nil, "empty available");
        CHECK([NSLocale mostPreferredLanguageOf:nil withPreferredLanguages:@[@"en"] forUsage:0 options:0] == nil, "nil available");
        // regions and scripts
        NSArray *wide = @[@"en", @"zh-Hans", @"zh-Hant", @"pt-BR", @"pt-PT"];
        expect(wide, @[@"zh-Hans-CN"], @"zh-Hans");
        expect(wide, @[@"zh_Hant"], @"zh-Hant");
        expect(wide, @[@"pt-BR"], @"pt-BR");
        expect(wide, @[@"pt-PT"], @"pt-PT");
        expect(@[@"en-US", @"en-GB"], @[@"en-GB"], @"en-GB");
        expect(@[@"en-US"], @[@"en"], @"en-US");
        NSString *a = [NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:@[@"de"] forUsage:0 options:0];
        NSString *b = [NSLocale mostPreferredLanguageOf:avail withPreferredLanguages:@[@"de"] forUsage:7 options:0x10];
        CHECK([a isEqual:b], "usage/options must be ignored");
    }
    printf("%s fails=%d\n", fails ? "FAILED" : "PASSED", fails);
    return fails != 0;
}
